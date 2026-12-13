/**
 * @file
 * @brief Пример работы модели и SQLite без графического интерфейса.
 */

#include "databasestorage.h"
#include "percentagediscount.h"

#include <QCoreApplication>
#include <QFileInfo>

#include <iostream>
#include <memory>
#include <stdexcept>

// Консольная демонстрация сохранения и восстановления той же модели, которую использует окно.
int main(int argc, char* argv[])
{
    QCoreApplication application(argc, argv);
    // Путь можно передать первым аргументом; иначе используется обычная рабочая база проекта.
    const auto path = application.arguments().size() > 1 ? application.arguments()[1]
                                                       : QStringLiteral("runtime/cafe.db");
    try {
        // Демонстрационные записи добавляются только в новый файл; существующие данные сохраняются.
        const bool newFile = !QFileInfo::exists(path);
        {
            // Вложенная область завершает жизнь первого соединения до повторного открытия базы.
            DatabaseStorage storage(path);
            storage.open(); storage.initializeSchema();
            if (newFile) {
                // Создаём каталог и оплаченный заказ обычными методами ядра, без прямых SQL-вставок.
                CafeService cafe;
                const auto dish = cafe.createDish("Цезарь", 32000, true, 250);
                cafe.createDish("Томатный суп", 24550, true, 300);
                const auto tea = cafe.createDrink("Чай", 15050, true, 300, true);
                cafe.createDrink("Лимонад", 16000, false, 400, false);
                const auto orderId = cafe.createOrder(3);
                cafe.addItemToOrder(orderId, dish, 2);
                cafe.addItemToOrder(orderId, tea, 1);
                auto* order = cafe.findOrder(orderId);
                order->setDiscount(std::make_unique<PercentageDiscount>(10));
                order->startPreparing(); order->markReady(); order->markServed(); order->markPaid();
                // Все связанные данные и счётчики сохраняются одной транзакцией.
                storage.saveCafe(cafe);
                std::cout << "Демонстрационные данные сохранены.\n";
            }
        }
        // Читаем данные в новый объект, чтобы показать восстановление после закрытия соединения.
        CafeService restored;
        DatabaseStorage reopened(path);
        reopened.open(); reopened.initializeSchema(); reopened.loadCafe(restored);
        std::cout << "База: " << QFileInfo(path).absoluteFilePath().toStdString()
                  << "\nПрочитано из SQLite. Позиций: " << restored.getMenu().getItems().size()
                  << "; заказов: " << restored.getOrders().size() << '\n';
        // Печатаем первый заказ, для которого разрешено создание итогового чека.
        for (const auto& order : restored.getOrders()) {
            if (order.getStatus() == OrderStatus::Served && order.isPaid()) {
                std::cout << restored.createReceipt(order.getId()).toText();
                break;
            }
        }
        return 0;
    }
    // При ошибке возвращаем ненулевой код, пригодный для запуска из терминала или скрипта.
    catch (const std::exception& error) {
        std::cerr << "SQLite: " << error.what() << '\n';
        return 1;
    }
}
