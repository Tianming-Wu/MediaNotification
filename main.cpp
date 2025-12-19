#include "notifywindow.h"

#include <QApplication>
#include <QLocale>
#include <QTranslator>
#include <QMessageBox>
#include <windows.h>

int main(int argc, char *argv[])
{
    // 创建全局命名互斥体，确保只有一个实例运行
    HANDLE hMutex = CreateMutexW(NULL, TRUE, L"Global\\MediaNotificationSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // 已有实例在运行
        if (hMutex) {
            CloseHandle(hMutex);
        }
        QApplication tempApp(argc, argv);
        QMessageBox::warning(nullptr,
            QObject::tr("Already Running"),
            QObject::tr("MediaNotification is already running."));
        return 0;
    }

    QApplication a(argc, argv);

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "MediaNotification_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }
    NotifyWindow w;
    // 不在启动时显示，等待媒体事件触发
    // w.show();
    
    int result = a.exec();
    
    // 释放互斥体
    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }
    
    return result;
}
