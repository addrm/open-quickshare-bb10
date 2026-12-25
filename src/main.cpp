#include <bb/cascades/Application>
#include <bb/cascades/QmlDocument>
#include <bb/cascades/AbstractPane>
#include <bb/device/HardwareInfo>

#include "quickshare.h"
#include "crypto.h"
#include "applog.h"

using namespace bb::cascades;

Q_DECL_EXPORT int main(int argc, char **argv)
{
    mlogPasang(); // first: everything after this lands in the Log screen
    Application app(argc, argv);
    QCoreApplication::setOrganizationName("OpenQuickShare");
    QCoreApplication::setApplicationName("OpenQuickShareBB10");

    QString model = bb::device::HardwareInfo().modelName();
    QuickShare qs("BlackBerry " + (model.isEmpty() ? QString("10") : model),
                  "/accounts/1000/shared/downloads"); // needs the access_shared permission
    AppLog appLog;

    QmlDocument *qml = QmlDocument::create("asset:///main.qml").parent(&app);
    qml->setContextProperty("qs", &qs);
    qml->setContextProperty("appLog", &appLog);
    Application::instance()->setScene(qml->createRootObject<AbstractPane>());

    if (crypto::selfTest()) {
        mlog("uji kriptografi OK");
        qs.start();
    } else {
        mlog("uji kriptografi GAGAL");
        qs.setError("Uji kriptografi gagal: OpenSSL di perangkat ini tidak cocok.");
    }
    return Application::exec();
}
