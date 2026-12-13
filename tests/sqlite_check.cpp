#include <gtest/gtest.h>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {

class SqliteTest : public ::testing::Test
{
protected:
    QString connectionName;
    QSqlDatabase database;
    void SetUp() override
    {
        connectionName = QUuid::createUuid().toString();
        database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(QStringLiteral(":memory:"));
        ASSERT_TRUE(database.open()) << database.lastError().text().toStdString();
        QSqlQuery query(database);
        ASSERT_TRUE(query.exec(QStringLiteral(
            "CREATE TABLE check_items (id INTEGER PRIMARY KEY, "
            "name TEXT NOT NULL, price_kopecks INTEGER NOT NULL)")))
            << query.lastError().text().toStdString();
    }
    void TearDown() override
    {
        database.close();
        database = QSqlDatabase();
        QSqlDatabase::removeDatabase(connectionName);
        EXPECT_FALSE(QSqlDatabase::contains(connectionName));
    }
};

TEST_F(SqliteTest, RoundTrip)
{
    QSqlQuery query(database);
    ASSERT_TRUE(query.prepare(QStringLiteral(
        "INSERT INTO check_items (name, price_kopecks) VALUES (?, ?)")));
    query.addBindValue(QStringLiteral("Салат"));
    query.addBindValue(QVariant::fromValue<qlonglong>(32000));
    ASSERT_TRUE(query.exec()) << query.lastError().text().toStdString();
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT name, price_kopecks FROM check_items")));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(query.value(0).toString(), QStringLiteral("Салат"));
    EXPECT_EQ(query.value(1).toLongLong(), 32000);
    EXPECT_FALSE(query.next());
}

TEST_F(SqliteTest, DuplicateIdIsRejected)
{
    QSqlQuery query(database);
    ASSERT_TRUE(query.exec(QStringLiteral("INSERT INTO check_items VALUES (1, 'Tea', 15000)")));
    EXPECT_FALSE(query.exec(QStringLiteral("INSERT INTO check_items VALUES (1, 'Coffee', 18000)")));
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT COUNT(*) FROM check_items")));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(query.value(0).toInt(), 1);
}

} // namespace
