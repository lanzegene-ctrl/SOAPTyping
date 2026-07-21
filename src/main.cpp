#include "Mainwindow/mainwindow.h"
#include <QApplication>
#include <QFile>
#include <QTextStream>
#include <QIcon>
#include <QDir>
#include "Core/core.h"
#include "log/log.h"

#include <QDateTime>
void myMessageOutput(QtMsgType type, const QMessageLogContext &/*context*/, const QString &msg)
{
    if (type < QtDebugMsg)
        return;
    static char s_types[5][6] = {"DEBUG", "WARN ", "ERROR", "FATAL", "INFO "};
    const char* szType = "DEBUG";
    if (type < 5) {
        szType = s_types[(int)type];
    }

    QString strlog = QString::asprintf("[%s][%s] %s\n",
                                       QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz").toLocal8Bit().data(),
                                       szType,
                                       msg.toLocal8Bit().data());


    static FILE* s_fp = NULL;
    if (s_fp) {
        fseek(s_fp, 0, SEEK_END);
        if (ftell(s_fp) > (2 << 20)) {
            fclose(s_fp);
            s_fp = NULL;
        }
    }

    if (!s_fp) {
        QString strLogfile = "log/qt_";
        strLogfile.append(QDateTime::currentDateTime().toString("yyyyMMddhhmmss"));
        strLogfile.append(".log");
        s_fp = fopen(strLogfile.toLocal8Bit().data(), "w");
    }

    if (s_fp) {
        fputs(strlog.toLocal8Bit().data(), s_fp);
    }
}

int main(int argc, char *argv[])
{
    // Qt6 起高分屏缩放与高清 pixmap 默认开启，无需再设置 AA_EnableHighDpiScaling /
    // AA_UseHighDpiPixmaps(这两个属性在 Qt6 中已成空操作)。

    //qInstallMessageHandler(myMessageOutput);
    QApplication a(argc, argv);

    // 决定 QStandardPaths::AppDataLocation 的目录名，必须在任何取该路径的代码之前设置，
    // 否则会退化成可执行文件名("soaptyping")。
    QCoreApplication::setApplicationName("SoapTyping");

    // 工作目录仍固定到可执行文件所在目录：包内的只读资源(如 font/)仍按相对路径读取。
    // 可写数据(配置/日志/数据库)一律不再走这里，改用 Core::GetAppDataDir()——
    // .app 包是签名的，往里写会让签名失效，且升级时整包替换会连数据一起丢。
    QDir::setCurrent(QCoreApplication::applicationDirPath());

    // 首次运行把包内的初始数据库拷到 Application Support 作为工作副本。
    // 必须早于任何数据库访问(MainWindow 构造即会用到)。
    Core::GetInstance()->SeedAppDataIfNeeded();

    // 往 config.ini 写入说明段。不预置任何生效配置：默认空白，用户照着说明自己加。
    Core::GetInstance()->WriteConfigHelp();

    // 全局窗口图标：主窗口及所有对话框统一使用该图标(资源中的 about.png 已替换为新 logo)
    a.setWindowIcon(QIcon(":/png/images/about.png"));

    QFile qssF(":/qss/qss");
    if(qssF.open(QFile::ReadOnly))
    {
        QTextStream stream(&qssF);
        QString sss = stream.readAll();
        a.setStyleSheet(sss);
    }
    qssF.close();

    const QString logDir = Core::GetInstance()->GetAppDataDir() + "/log";
    QDir().mkpath(logDir);
    log_init(LL_DEBUG, "test", logDir.toLocal8Bit().constData());

    MainWindow w;
    w.InitData();
    w.show();

    LOG_DEBUG("%s","SOAPTyping end");
    return a.exec();
}
