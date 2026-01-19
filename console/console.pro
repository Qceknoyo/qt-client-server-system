# ПРОСТОЙ ИСПРАВЛЕННЫЙ ВАРИАНТ .pro файла:
QT = core
CONFIG += c++17 cmdline
QT += core network

SOURCES += \
    clientworker.cpp \
    main.cpp \
    server.cpp

HEADERS += \
    clientworker.h \
    server.h

INCLUDEPATH += $$PWD/../../MyLib
DEPENDPATH += $$PWD/../../MyLib

# ВАЖНО: Используем ТОЛЬКО debug версию, пока нет release
LIBS += -L"$$PWD/../../MyLib/build/Desktop_Qt_6_10_1_shared_MinGW_w64_MINGW64_MSYS2-release/release/"
LIBS += -lmylib



# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
