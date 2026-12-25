BASEDIR = $$quote($$_PRO_FILE_PWD_)

SOURCES += $$quote($$BASEDIR/src/main.cpp) \
    $$quote($$BASEDIR/src/applog.cpp) \
    $$quote($$BASEDIR/src/proto.cpp) \
    $$quote($$BASEDIR/src/crypto.cpp) \
    $$quote($$BASEDIR/src/session.cpp) \
    $$quote($$BASEDIR/src/inbound.cpp) \
    $$quote($$BASEDIR/src/outbound.cpp) \
    $$quote($$BASEDIR/src/discovery.cpp) \
    $$quote($$BASEDIR/src/quickshare.cpp)
HEADERS += $$quote($$BASEDIR/src/applog.h) \
    $$quote($$BASEDIR/src/proto.h) \
    $$quote($$BASEDIR/src/crypto.h) \
    $$quote($$BASEDIR/src/session.h) \
    $$quote($$BASEDIR/src/inbound.h) \
    $$quote($$BASEDIR/src/outbound.h) \
    $$quote($$BASEDIR/src/discovery.h) \
    $$quote($$BASEDIR/src/quickshare.h)
INCLUDEPATH += $$quote($$BASEDIR/src)
OTHER_FILES += $$quote($$BASEDIR/assets/main.qml) \
    $$quote($$BASEDIR/bar-descriptor.xml)

TRANSLATIONS = $$quote($${TARGET}.ts)
