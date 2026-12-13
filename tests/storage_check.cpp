#include <gtest/gtest.h>
#include "databasestorage.h"
#include "dish.h"
#include "drink.h"
#include "fixeddiscount.h"
#include "percentagediscount.h"

#include <QCoreApplication>
#include <QFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>

#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

template<class Operation>
void expectFailure(Operation operation)
{
    EXPECT_THROW(operation(), std::exception);
}

void edit(const QString& path, const QString& sql)
{
    const auto name = QUuid::createUuid().toString();
    QString error;
    {
        auto database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        database.setDatabaseName(path);
        if (!database.open()) error = database.lastError().text();
        else {
            {
                QSqlQuery query(database);
                if (!query.exec(sql)) error = query.lastError().text();
            }
            database.close();
        }
    }
    QSqlDatabase::removeDatabase(name);
    if (!error.isEmpty()) throw std::runtime_error(error.toStdString());
}

void corrupt(const QString& path, const QString& sql)
{
    // CHECK отключён только для тестового подключения, чтобы проверить защиту загрузчика.
    const auto name = QUuid::createUuid().toString();
    QString error;
    {
        auto database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        database.setDatabaseName(path);
        if (!database.open()) error = database.lastError().text();
        else {
            {
                QSqlQuery query(database);
                if (!query.exec(QStringLiteral("PRAGMA ignore_check_constraints=ON")) || !query.exec(sql)) error = query.lastError().text();
            }
            database.close();
        }
    }
    QSqlDatabase::removeDatabase(name);
    if (!error.isEmpty()) throw std::runtime_error(error.toStdString());
}

std::string fingerprint(const CafeService& cafe)
{
    std::ostringstream text;
    text << cafe.getNextMenuItemId() << ' ' << cafe.getNextOrderId();
    for (const auto* item : cafe.getMenu().getItems()) {
        text << '\n' << item->getId() << ' ' << static_cast<int>(item->getKind()) << ' ' << item->getName()
             << ' ' << item->getPriceKopecks() << ' ' << item->isAvailable() << ' ' << item->getPortionDescription();
    }
    for (const auto& order : cafe.getOrders()) {
        text << '\n' << order.getId() << ' ' << order.getTableNumber() << ' ' << order.getCreatedAtUnixSeconds()
             << ' ' << static_cast<int>(order.getStatus()) << ' ' << order.isPaid() << ' '
             << order.getSubtotalKopecks() << ' ' << order.getDiscountKopecks() << ' ' << order.getTotalKopecks();
        if (order.getDiscount()) text << ' ' << static_cast<int>(order.getDiscount()->getKind()) << ' ' << order.getDiscount()->getValue();
        for (const auto& line : order.getItems()) {
            text << '\n' << line.getMenuItemId() << ' ' << line.getName() << ' ' << line.getPortionDescription()
                 << ' ' << line.getUnitPriceKopecks() << ' ' << line.getQuantity();
        }
    }
    return text.str();
}

CafeService makeCafe()
{
    CafeService cafe;
    const auto dish = cafe.createDish("Суп '); DROP TABLE orders; --", 24550, true, 300);
    cafe.createDrink("Чай", 15050, true, 300, true);
    cafe.createDrink("Лимонад", 16000, false, 400, false);
    cafe.createDish("Бесплатная порция", 0, true, 100);
    for (int index = 0; index < 6; ++index) {
        const auto orderId = cafe.createOrder(index + 1);
        auto* order = cafe.findOrder(orderId);
        if (index == 5) { order->cancel(); continue; }
        cafe.addItemToOrder(orderId, dish, 2);
        cafe.addItemToOrder(orderId, 2, 1);
        if (index == 0) order->setDiscount(std::make_unique<PercentageDiscount>(100));
        if (index == 2) order->setDiscount(std::make_unique<FixedDiscount>(7000));
        if (index == 4) order->setDiscount(std::make_unique<PercentageDiscount>(10));
        if (index >= 1) order->startPreparing();
        if (index >= 2) order->markReady();
        if (index >= 3) order->markServed();
        if (index == 4) order->markPaid();
    }
    cafe.removeMenuItem(dish); // В заказах остаётся исторический снимок.
    const auto removed = cafe.createDish("Удалено до сохранения", 100, true, 100);
    cafe.removeMenuItem(removed); // Этот ID есть только в счётчике.
    return cafe;
}

void saveFixture(const QString& path)
{
    auto cafe = makeCafe();
    DatabaseStorage storage(path);
    storage.open(); storage.initializeSchema(); storage.saveCafe(cafe);
}

class StorageTest : public ::testing::Test
{
protected:
    QTemporaryDir temporary;
    QString directory;
    QString path;
    qsizetype connectionsBefore = 0;
    void SetUp() override
    {
        ASSERT_TRUE(temporary.isValid());
        directory = temporary.path();
        path = directory + QStringLiteral("/cafe.db");
        connectionsBefore = QSqlDatabase::connectionNames().size();
    }
    void TearDown() override
    {
        EXPECT_EQ(QSqlDatabase::connectionNames().size(), connectionsBefore);
    }
};

TEST_F(StorageTest, RoundTrip)
{
    const auto connections = QSqlDatabase::connectionNames().size();
    auto original = makeCafe();
    const auto expected = fingerprint(original);
    const auto receipt = original.createReceipt(5).toText();
    {
        DatabaseStorage storage(path);
        expectFailure([&] { storage.initializeSchema(); });
        expectFailure([&] { storage.saveCafe(original); });
        expectFailure([&] { storage.loadMenu(); });
        storage.open(); storage.open(); storage.initializeSchema(); storage.initializeSchema();
        EXPECT_TRUE((storage.isOpen())) << "Database did not open";
        storage.saveCafe(original);
    }
    {
        DatabaseStorage storage(path);
        storage.open(); storage.initializeSchema();
        CafeService restored;
        storage.loadCafe(restored);
        EXPECT_TRUE((fingerprint(restored) == expected)) << "Model changed after closing and reopening database";
        EXPECT_TRUE((restored.createReceipt(5).toText() == receipt)) << "Receipt changed after reopen";
        EXPECT_TRUE((dynamic_cast<const Drink*>(restored.findMenuItem(2))->isHot())) << "Hot drink type was not restored";
        EXPECT_TRUE((!dynamic_cast<const Drink*>(restored.findMenuItem(3))->isHot())) << "Cold drink type was not restored";
        auto menu = storage.loadMenu(); auto orders = storage.loadOrders();
        storage.saveMenu(menu); storage.saveOrders(orders);
        CafeService partial;
        storage.loadCafe(partial);
        EXPECT_TRUE((fingerprint(partial) == expected)) << "Separate menu/orders operations changed data";
        EXPECT_TRUE((restored.createDish("После загрузки", 100, true, 100) == 6)) << "Deleted unreferenced ID was reused";
        EXPECT_TRUE((restored.createOrder(8) == 7)) << "Order ID did not continue";
        storage.close(); storage.close();
        EXPECT_TRUE((!storage.isOpen())) << "Database did not close";
    }
    EXPECT_TRUE((QSqlDatabase::connectionNames().size() == connections)) << "Named connection leaked";

}

TEST_F(StorageTest, Rollback)
{
    saveFixture(path);
    DatabaseStorage storage(path);
    storage.open(); storage.initializeSchema();
    CafeService old;
    storage.loadCafe(old);
    const auto expected = fingerprint(old);
    auto changed = makeCafe(); changed.findMenuItem(2)->rename("Изменено");
    edit(path, QStringLiteral("CREATE TRIGGER reject_line BEFORE INSERT ON order_items BEGIN SELECT RAISE(ABORT,'test failure'); END"));
    expectFailure([&] { storage.saveCafe(changed); });
    CafeService after;
    storage.loadCafe(after);
    EXPECT_TRUE((fingerprint(after) == expected)) << "Failed save did not roll back menu, orders and counters together";
    edit(path, QStringLiteral("DROP TRIGGER reject_line"));
    storage.saveCafe(changed);
    storage.loadCafe(after);
    EXPECT_TRUE((fingerprint(after) == fingerprint(changed))) << "Save after rollback failed";

    Menu invalid;
    invalid.addItem(std::make_unique<Dish>(std::numeric_limits<std::uint64_t>::max(), "Блюдо", 100, true, 100));
    expectFailure([&] { storage.saveMenu(invalid); });
    std::vector<Order> duplicate;
    duplicate.emplace_back(1,1); duplicate.emplace_back(1,2);
    expectFailure([&] { storage.saveOrders(duplicate); });
    storage.loadCafe(after);
    EXPECT_TRUE((fingerprint(after) == fingerprint(changed))) << "Rejected partial save changed data";

}

TEST_F(StorageTest, LegacyDuplicates)
{
    saveFixture(path);
    std::string expected;
    std::string receipt;
    {
        DatabaseStorage storage(path); storage.open(); storage.initializeSchema();
        CafeService original; storage.loadCafe(original);
        expected = fingerprint(original);
        receipt = original.createReceipt(5).toText();
    }
    for (int orderId : {1, 5}) {
        edit(path, QStringLiteral("UPDATE order_items SET quantity=1 WHERE order_id=%1 AND line_index=0").arg(orderId));
        edit(path, QStringLiteral("INSERT INTO order_items SELECT order_id,2,menu_item_id,name,portion_description,unit_price_kopecks,1 FROM order_items WHERE order_id=%1 AND line_index=0").arg(orderId));
    }
    {
        DatabaseStorage storage(path); storage.open(); storage.initializeSchema();
        CafeService restored; storage.loadCafe(restored);
        EXPECT_TRUE((fingerprint(restored) == expected)) << "Legacy consolidation changed snapshots, quantities or metadata";
        EXPECT_TRUE((restored.createReceipt(5).toText() == receipt)) << "Legacy consolidation changed receipt";
        storage.saveCafe(restored);
    }
    {
        DatabaseStorage storage(path); storage.open(); storage.initializeSchema();
        CafeService restored; storage.loadCafe(restored);
        EXPECT_TRUE((fingerprint(restored) == expected)) << "Merged rows changed after another save and reopen";
    }

}

TEST_F(StorageTest, BadRows)
{
    const QStringList badSql{
        QStringLiteral("UPDATE menu_items SET price_kopecks=1.5 WHERE id=2"),
        QStringLiteral("UPDATE menu_items SET available=2 WHERE id=2"),
        QStringLiteral("UPDATE menu_items SET name='   ' WHERE id=2"),
        QStringLiteral("UPDATE orders SET status='unknown' WHERE id=1"),
        QStringLiteral("UPDATE orders SET paid=1 WHERE id=1"),
        QStringLiteral("UPDATE orders SET discount_value=101 WHERE id=5"),
        QStringLiteral("UPDATE orders SET created_at=-1 WHERE id=1"),
        QStringLiteral("UPDATE order_items SET quantity=0 WHERE order_id=1"),
        QStringLiteral("UPDATE order_items SET line_index=9 WHERE order_id=1 AND line_index=0"),
        QStringLiteral("UPDATE order_items SET order_id=999 WHERE order_id=1"),
        QStringLiteral("UPDATE id_counters SET last_id=0 WHERE name='menu'"),
        QStringLiteral("DELETE FROM id_counters WHERE name='order'")
    };
    int number = 0;
    for (const auto& sql : badSql) {
        const auto path = directory + QStringLiteral("/bad-%1.db").arg(number++);
        saveFixture(path);
        DatabaseStorage storage(path);
        storage.open(); storage.initializeSchema();
        CafeService target;
        target.createDish("Не потерять", 100, true, 100);
        const auto before = fingerprint(target);
        corrupt(path, sql);
        expectFailure([&] { storage.loadCafe(target); });
        EXPECT_TRUE((fingerprint(target) == before)) << "Bad database replaced the current model";
    }

}

QByteArray bytes(const QString& path)
{
    QFile file(path); EXPECT_TRUE((file.open(QIODevice::ReadOnly))) << "Cannot read test file"; return file.readAll();
}

TEST_F(StorageTest, FilesAndVersions)
{
    const auto corruptPath = directory + QStringLiteral("/not-a-database.db");
    { QFile file(corruptPath); EXPECT_TRUE((file.open(QIODevice::WriteOnly))) << "Cannot create corrupt test file"; file.write("not a SQLite database"); }
    const auto corruptBefore = bytes(corruptPath);
    { DatabaseStorage storage(corruptPath); expectFailure([&] { storage.open(); }); }
    EXPECT_TRUE((bytes(corruptPath) == corruptBefore)) << "Corrupt file was overwritten";
    const auto newer = directory + QStringLiteral("/newer.db");
    saveFixture(newer); edit(newer, QStringLiteral("PRAGMA user_version=99"));
    const auto newerBefore = bytes(newer);
    { DatabaseStorage storage(newer); storage.open(); expectFailure([&] { storage.initializeSchema(); }); }
    EXPECT_TRUE((bytes(newer) == newerBefore)) << "Unknown schema version was modified";
    const auto unknown = directory + QStringLiteral("/unknown.db");
    edit(unknown, QStringLiteral("CREATE TABLE personal_data(value TEXT)"));
    const auto unknownBefore = bytes(unknown);
    { DatabaseStorage storage(unknown); storage.open(); expectFailure([&] { storage.initializeSchema(); }); }
    EXPECT_TRUE((bytes(unknown) == unknownBefore)) << "Unknown schema was modified";
    expectFailure([&] { DatabaseStorage storage(QStringLiteral(" ")); });
    { DatabaseStorage storage(directory); expectFailure([&] { storage.open(); }); }

}

TEST_F(StorageTest, RestoreAndLimits)
{
    const auto maximum = std::numeric_limits<std::int64_t>::max();
    auto line = OrderItem::restore(9, "Снимок", "200 г", 105, 2);
    auto restored = Order::restore(42, 3, 1234567, {line}, OrderStatus::Served, true,
                                   std::make_unique<PercentageDiscount>(10));
    EXPECT_TRUE((restored.getCreatedAtUnixSeconds() == 1234567 && restored.getTotalKopecks() == 189)) << "Core restoration changed data";
    expectFailure([&] { OrderItem::restore(0,"Имя","200 г",100,1); });
    expectFailure([&] { OrderItem::restore(1," ","200 г",100,1); });
    expectFailure([&] { OrderItem::restore(1,"Имя","",100,1); });
    expectFailure([&] { OrderItem::restore(1,"Имя","200 г",-1,1); });
    expectFailure([&] { OrderItem::restore(1,"Имя","200 г",100,0); });
    expectFailure([&] { OrderItem::restore(1,"Имя","200 г",maximum,2); });
    expectFailure([&] { Order::restore(1,1,-1,{},OrderStatus::Created,false); });
    expectFailure([&] { Order::restore(1,1,1,{},static_cast<OrderStatus>(999),false); });
    expectFailure([&] { Order::restore(1,1,1,{},OrderStatus::Preparing,false); });
    expectFailure([&] { Order::restore(1,1,1,{line},OrderStatus::Cancelled,true); });
    const auto huge = OrderItem::restore(1,"Набор","100 г",maximum,1);
    expectFailure([&] { Order::restore(1,1,1,{huge,huge},OrderStatus::Created,false); });

    CafeService cafe;
    Menu menu; menu.addItem(std::make_unique<Dish>(static_cast<std::uint64_t>(maximum),"Набор",maximum,true,100));
    std::vector<Order> orders; orders.push_back(std::move(restored));
    cafe.replaceData(std::move(menu),std::move(orders));
    { DatabaseStorage storage(path); storage.open(); storage.initializeSchema(); storage.saveCafe(cafe); }
    { DatabaseStorage storage(path); storage.open(); storage.initializeSchema(); CafeService loaded; storage.loadCafe(loaded);
      EXPECT_TRUE((fingerprint(loaded) == fingerprint(cafe))) << "SQLite maximum money/ID or restoration time changed";
      expectFailure([&] { loaded.createDish("Новый",1,true,100); }); }

}

} // namespace
