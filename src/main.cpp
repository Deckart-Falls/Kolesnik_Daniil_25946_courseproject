/**
 * @file
 * @brief Запуск приложения и главного окна Qt.
 */

#include "ui/MainWindow.h"

#include <QApplication>
#include <QCoreApplication>

// Точка входа оконного приложения; argc и argv передаются Qt для обработки параметров запуска.
int main(int argc, char* argv[])
{
    // QApplication создаётся раньше любых виджетов и управляет событиями приложения.
    QApplication application(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Cafe Orders"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    // Окно живёт до завершения main(); show() делает его видимым.
    MainWindow window;
    window.show();

    // Цикл событий ожидает нажатия кнопок, перерисовку и другие события до завершения приложения.
    return application.exec();
}
