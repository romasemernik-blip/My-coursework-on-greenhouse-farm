#include "Class/UI/Header/MainWindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MainWindow window;
    // Рабочее окно не показывается и игровой таймер не запускается,
    // пока не загружены исходные файлы и не выбран оператор.
    if (!window.initialize_startup()) {
        return 0;
    }

    window.show();
    return QApplication::exec();
}
