APP_NAME = OpenQuickShare

CONFIG += qt warn_on cascades10 no_include_pwd  # project path has a space; qcc rejects it in -I
QT += network
LIBS += -lbb -lbbdevice -lbbsystem -lbbplatform -lbbcascadespickers -lcrypto -ldns_sd

include(config.pri)
