#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <iostream>

int main(int argc, char* argv[])
{
    QCoreApplication application(argc, argv);

    auto database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    database.setDatabaseName(QStringLiteral(":memory:"));

    if (!database.open()) {
        std::cerr << database.lastError().text().toStdString() << '\n';
        return 1;
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "CREATE TABLE check_items (id INTEGER PRIMARY KEY, "
            "name TEXT NOT NULL, price_kopecks INTEGER NOT NULL)"))) {
        std::cerr << query.lastError().text().toStdString() << '\n';
        return 1;
    }

    if (!query.prepare(QStringLiteral(
            "INSERT INTO check_items (name, price_kopecks) VALUES (?, ?)"))) {
        std::cerr << query.lastError().text().toStdString() << '\n';
        return 1;
    }
    query.addBindValue(QStringLiteral("Салат"));
    query.addBindValue(QVariant::fromValue<qlonglong>(32000));

    if (!query.exec()) {
        std::cerr << query.lastError().text().toStdString() << '\n';
        return 1;
    }

    if (!query.exec(QStringLiteral("SELECT name, price_kopecks FROM check_items"))
        || !query.next()) {
        std::cerr << "SQLite read failed: "
                  << query.lastError().text().toStdString() << '\n';
        return 1;
    }

    if (query.value(0).toString() != QStringLiteral("Салат")
        || query.value(1).toLongLong() != 32000 || query.next()) {
        std::cerr << "SQLite round-trip values do not match\n";
        return 1;
    }

    std::cout << "SQLite driver, insert and select: OK\n";
    return 0;
}
