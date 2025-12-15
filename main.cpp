#include <QApplication>
#include <QIcon>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    const QIcon appIcon(
        QStringLiteral(":/icons/Gemini_Generated_Image_2zqj142zqj142zqj.png"));
    a.setWindowIcon(appIcon);

    MainWindow w;
    w.setWindowIcon(appIcon);
    w.show();
    return a.exec();
}
