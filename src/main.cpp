#include <QApplication>

#include "ui/MainWindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    MainWindow window;

    window.resize(640 * 1.5, 480 * 1.5);
    window.show();

    return app.exec();
}
