#include "crypto.h"

#include <openssl/rand.h>
#include <openssl/sha.h>
#include <openssl/hmac.h>
#include <openssl/evp.h>
#include <openssl/ec.h>
#include <openssl/ecdh.h>
#include <openssl/obj_mac.h>
#include <openssl/bn.h>

namespace crypto {

static const unsigned char *u(const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); }

QByteArray random(int n)
{
    QByteArray b(n, 0);
    RAND_bytes(reinterpret_cast<unsigned char *>(b.data()), n);
    return b;
}

QByteArray sha256(const QByteArray &d)
{
    QByteArray o(SHA256_DIGEST_LENGTH, 0);
    SHA256(u(d), d.size(), reinterpret_cast<unsigned char *>(o.data()));
    return o;
}

QByteArray sha512(const QByteArray &d)
{
    QByteArray o(SHA512_DIGEST_LENGTH, 0);
    SHA512(u(d), d.size(), reinterpret_cast<unsigned char *>(o.data()));
    return o;
}

QByteArray hmacSha256(const QByteArray &key, const QByteArray &d)
{
    QByteArray o(32, 0);
    unsigned int len = 32;
    HMAC(EVP_sha256(), key.constData(), key.size(), u(d), d.size(),
         reinterpret_cast<unsigned char *>(o.data()), &len);
    return o;
}

bool equalConstTime(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size()) return false;
    unsigned char r = 0;
    for (int i = 0; i < a.size(); ++i) r |= a[i] ^ b[i];
    return r == 0;
}

QByteArray hkdf(const QByteArray &salt, const QByteArray &ikm, const QByteArray &info, int len)
{
    QByteArray prk = hmacSha256(salt, ikm), okm, t;
    for (char i = 1; okm.size() < len; ++i) {
        t = hmacSha256(prk, t + info + QByteArray(1, i));
        okm += t;
    }
    return okm.left(len);
}

QByteArray aes256cbc(bool encrypt, const QByteArray &key, const QByteArray &iv, const QByteArray &d)
{
    if (key.size() < 32 || iv.size() != 16) return QByteArray();
    QByteArray out(d.size() + 16, 0);
    int n1 = 0, n2 = 0;
    EVP_CIPHER_CTX ctx;
    EVP_CIPHER_CTX_init(&ctx);
    bool ok = EVP_CipherInit_ex(&ctx, EVP_aes_256_cbc(), NULL, u(key), u(iv), encrypt ? 1 : 0)
        && EVP_CipherUpdate(&ctx, reinterpret_cast<unsigned char *>(out.data()), &n1, u(d), d.size())
        && EVP_CipherFinal_ex(&ctx, reinterpret_cast<unsigned char *>(out.data()) + n1, &n2);
    EVP_CIPHER_CTX_cleanup(&ctx);
    if (!ok) return QByteArray();
    out.resize(n1 + n2);
    return out;
}

P256::P256() : key(EC_KEY_new_by_curve_name(NID_X9_62_prime256v1))
{
    if (key && !EC_KEY_generate_key(key)) { EC_KEY_free(key); key = 0; }
}

P256::~P256() { if (key) EC_KEY_free(key); }

QByteArray P256::coord(bool wantX) const
{
    QByteArray o(32, 0);
    BIGNUM *x = BN_new(), *y = BN_new();
    if (EC_POINT_get_affine_coordinates_GFp(EC_KEY_get0_group(key), EC_KEY_get0_public_key(key), x, y, NULL)) {
        BIGNUM *c = wantX ? x : y;
        int n = BN_num_bytes(c);
        BN_bn2bin(c, reinterpret_cast<unsigned char *>(o.data()) + 32 - n);
    }
    BN_free(x);
    BN_free(y);
    return o;
}

QByteArray P256::x() const { return coord(true); }
QByteArray P256::y() const { return coord(false); }

QByteArray P256::sharedSecret(const QByteArray &px, const QByteArray &py) const
{
    const EC_GROUP *g = EC_KEY_get0_group(key);
    BIGNUM *x = BN_bin2bn(u(px), px.size(), NULL), *y = BN_bin2bn(u(py), py.size(), NULL);
    EC_POINT *p = EC_POINT_new(g);
    QByteArray o(32, 0);
    // The peer's point must be on the curve, or ECDH leaks our key (invalid-curve attack).
    bool ok = x && y && p
        && EC_POINT_set_affine_coordinates_GFp(g, p, x, y, NULL)
        && EC_POINT_is_on_curve(g, p, NULL) == 1
        && ECDH_compute_key(o.data(), 32, p, key, NULL) == 32;
    EC_POINT_free(p);
    BN_free(x);
    BN_free(y);
    return ok ? o : QByteArray();
}

bool selfTest()
{
    // RFC 5869, test case 1
    QByteArray okm = hkdf(QByteArray::fromHex("000102030405060708090a0b0c"),
                          QByteArray(22, 0x0b),
                          QByteArray::fromHex("f0f1f2f3f4f5f6f7f8f9"), 42);
    if (okm.toHex() != "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865")
        return false;
    QByteArray k = random(32), iv = random(16), msg("quick share self test");
    if (aes256cbc(false, k, iv, aes256cbc(true, k, iv, msg)) != msg) return false;
    P256 a, b;
    if (!a.ok() || !b.ok()) return false;
    QByteArray s1 = a.sharedSecret(b.x(), b.y()), s2 = b.sharedSecret(a.x(), a.y());
    return !s1.isEmpty() && s1 == s2;
}

}
