#include "MainWindow.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Тренировка");
    resize(400, 200);

    // Контейнер для элементов окна
    auto* content = new QWidget(this);
    setCentralWidget(content);

    // Вертикальное расположение элементов
    auto* layout = new QVBoxLayout(content);

    // Создаём элементы
    auto* nameInput = new QLineEdit(content);
    nameInput->setPlaceholderText("Введите название блюда");

    auto* button = new QPushButton("Показать", content);

    auto* result = new QLabel("Здесь появится результат", content);

    layout->addWidget(nameInput);
    layout->addWidget(button);
    layout->addWidget(result);

    // Действие при нажатии кнопки
    connect(button, &QPushButton::clicked,
            this, [nameInput, result]() {
            result->setText(nameInput->text());});
}
