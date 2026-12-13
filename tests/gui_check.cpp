#include <gtest/gtest.h>
#include "MainWindow.h"
#include "drink.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include <QUuid>
#include <stdexcept>

namespace {

template<class T> T* get(QObject& parent, const char* name)
{
    auto* widget = parent.findChild<T*>(QString::fromLatin1(name));
    if (!widget) throw std::runtime_error(std::string("Widget missing: ") + name);
    return widget;
}
void click(QObject& parent, const char* name)
{
    auto* widget = get<QPushButton>(parent, name);
    if (!widget->isEnabled()) throw std::runtime_error(std::string("Button disabled: ") + name);
    widget->click();
    QApplication::processEvents();
}
bool enabled(QObject& parent, const char* name) { return get<QPushButton>(parent, name)->isEnabled(); }
void tab(MainWindow& window, int index) { get<QTabWidget>(window, "tabs")->setCurrentIndex(index); }
void input(MainWindow& window, const char* name, const QString& value) { get<QLineEdit>(window, name)->setText(value); }
void selectItem(MainWindow& window, std::uint64_t id)
{
    auto* selector = get<QComboBox>(window, "itemSelector");
    const int index = selector->findData(QVariant::fromValue<qulonglong>(id));
    EXPECT_TRUE((index >= 0)) << "Menu item missing from selector";
    selector->setCurrentIndex(index);
}
CafeService load(const QString& path)
{
    DatabaseStorage storage(path);
    storage.open(); storage.initializeSchema();
    CafeService model; storage.loadCafe(model); return model;
}
void sql(const QString& path, const QString& command)
{
    const auto name = QUuid::createUuid().toString();
    QString error;
    {
        auto connection = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        connection.setDatabaseName(path);
        if (!connection.open()) error = connection.lastError().text();
        else {
            { QSqlQuery query(connection); if (!query.exec(command)) error = query.lastError().text(); }
            connection.close();
        }
    }
    QSqlDatabase::removeDatabase(name);
    if (!error.isEmpty()) throw std::runtime_error(error.toStdString());
}
void preview(QWidget& widget, const QString& name)
{
    const auto directory = qEnvironmentVariable("CAFE_UI_PREVIEW_DIR");
    if (directory.isEmpty()) return;
    EXPECT_TRUE((QDir().mkpath(directory))) << "Cannot create preview directory";
    QApplication::processEvents();
    EXPECT_TRUE((widget.grab().save(directory + QLatin1Char('/') + name + QStringLiteral(".png")))) << "Cannot save GUI preview";
}
void answerClose(const QString& text, bool& answered)
{
    QTimer::singleShot(0, [&answered, text] {
        auto* question = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (!question) return;
        for (auto* action : question->buttons()) {
            if (action->text() == text) { answered = true; action->click(); return; }
        }
        question->reject();
    });
}

class GuiTest : public ::testing::Test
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

TEST_F(GuiTest, Workflow)
{
    QString expectedReceipt;
    {
        MainWindow window(nullptr, path);
        window.show(); QApplication::processEvents();
        EXPECT_TRUE((get<QTabWidget>(window, "tabs")->isEnabled())) << "New database did not open";
        EXPECT_TRUE((get<QTableWidget>(window, "menuTable")->rowCount() == 4)) << "First-run menu missing";
        EXPECT_TRUE((get<QListWidget>(window, "orderList")->count() == 0)) << "Unexpected demo order";
        get<QSpinBox>(window, "tableNumber")->setValue(3);
        click(window, "createOrderButton");
        EXPECT_TRUE((!enabled(window, "prepareButton") && !enabled(window, "payButton"))) << "Empty order can prepare/pay";
        selectItem(window, 4);
        EXPECT_TRUE((!enabled(window, "addItemButton"))) << "Unavailable item can be ordered";
        selectItem(window, 1);
        get<QSpinBox>(window, "addQuantity")->setValue(2);
        click(window, "addItemButton");
        selectItem(window, 3);
        get<QSpinBox>(window, "addQuantity")->setValue(1);
        click(window, "addItemButton");
        auto* lines = get<QTableWidget>(window, "orderLines");
        EXPECT_TRUE((lines->rowCount() == 2)) << "Order rows missing";
        click(window, "addItemButton"); // Ещё один капучино увеличивает количество.
        EXPECT_TRUE((lines->rowCount() == 2 && lines->item(1, 3)->text() == QStringLiteral("2"))) << "Repeated GUI item created another row";
        EXPECT_TRUE((load(path).findOrder(1)->getItems()[1].getQuantity() == 2)) << "Merged quantity not persisted";
        lines->selectRow(1);
        get<QSpinBox>(window, "lineQuantity")->setValue(1);
        click(window, "changeQuantityButton");
        lines->selectRow(0);
        get<QSpinBox>(window, "lineQuantity")->setValue(3);
        click(window, "changeQuantityButton");
        EXPECT_TRUE((load(path).findOrder(1)->getSubtotalKopecks() == 114000)) << "Quantity not saved";
        lines->selectRow(0); click(window, "removeLineButton");
        selectItem(window, 1); get<QSpinBox>(window, "addQuantity")->setValue(2); click(window, "addItemButton");
        auto* discount = get<QComboBox>(window, "discountType");
        discount->setCurrentIndex(1); input(window, "discountValue", "10"); click(window, "applyDiscountButton");
        EXPECT_TRUE((load(path).findOrder(1)->getTotalKopecks() == 73800)) << "Percentage discount wrong";
        discount->setCurrentIndex(2); input(window, "discountValue", "20.50"); click(window, "applyDiscountButton");
        EXPECT_TRUE((load(path).findOrder(1)->getTotalKopecks() == 79950)) << "Fixed discount wrong";
        discount->setCurrentIndex(0); click(window, "applyDiscountButton");
        discount->setCurrentIndex(1); input(window, "discountValue", "101"); click(window, "applyDiscountButton");
        EXPECT_TRUE((!get<QLabel>(window, "errorLabel")->text().isEmpty())) << "Invalid discount not reported";
        EXPECT_TRUE((load(path).findOrder(1)->getDiscount() == nullptr)) << "Invalid discount changed database";
        input(window, "discountValue", "10"); click(window, "applyDiscountButton");

        tab(window, 1);
        auto* menu = get<QTableWidget>(window, "menuTable");
        menu->selectRow(0);
        input(window, "menuName", QStringLiteral("Цезарь новый")); input(window, "menuPrice", "350,00");
        click(window, "saveMenuButton");
        auto changed = load(path);
        EXPECT_TRUE((changed.findMenuItem(1)->getPriceKopecks() == 35000)) << "Menu edit not saved";
        EXPECT_TRUE((changed.findOrder(1)->getItems()[1].getUnitPriceKopecks() == 32000)) << "Historical order price changed";
        click(window, "newMenuButton");
        get<QComboBox>(window, "menuType")->setCurrentIndex(1);
        input(window, "menuName", QStringLiteral("Чай")); input(window, "menuPrice", "150,5");
        get<QSpinBox>(window, "menuPortion")->setValue(300);
        get<QCheckBox>(window, "menuHot")->setChecked(true);
        click(window, "saveMenuButton");
        auto added = load(path);
        EXPECT_TRUE((added.findMenuItem(5)->getPriceKopecks() == 15050)) << "Decimal money conversion wrong";
        EXPECT_TRUE((dynamic_cast<const Drink*>(added.findMenuItem(5))->isHot())) << "Drink flags lost";
        get<QCheckBox>(window, "menuHot")->setChecked(false);
        get<QCheckBox>(window, "menuAvailable")->setChecked(false);
        click(window, "saveMenuButton");
        auto edited = load(path);
        EXPECT_TRUE((!dynamic_cast<const Drink*>(edited.findMenuItem(5))->isHot() && !edited.findMenuItem(5)->isAvailable())) << "Drink edit lost";
        preview(window, "menu");
        click(window, "removeMenuButton");
        EXPECT_TRUE((!load(path).findMenuItem(5))) << "Menu removal not saved";
        for (const auto& invalid : {QStringLiteral("-1"), QStringLiteral("1,005"), QStringLiteral("92233720368547758,08"), QStringLiteral("nan")}) {
            input(window, "menuName", QStringLiteral("Проверка")); input(window, "menuPrice", invalid);
            click(window, "saveMenuButton");
            EXPECT_TRUE((menu->rowCount() == 4 && !get<QLabel>(window, "errorLabel")->text().isEmpty())) << "Invalid price accepted";
        }
        input(window, "menuName", "   "); input(window, "menuPrice", "1"); click(window, "saveMenuButton");
        EXPECT_TRUE((menu->rowCount() == 4)) << "Blank name accepted";
        menu->selectRow(0); click(window, "removeMenuButton"); // Удаляем источник исторической строки.
        tab(window, 0);
        click(window, "createOrderButton"); click(window, "cancelButton");
        EXPECT_TRUE((!enabled(window, "addItemButton") && !enabled(window, "payButton"))) << "Cancelled order editable";
        get<QListWidget>(window, "orderList")->setCurrentRow(0);
        click(window, "prepareButton");
        EXPECT_TRUE((!enabled(window, "addItemButton") && !enabled(window, "applyDiscountButton") && !enabled(window, "cancelButton"))) << "Preparing order editable";
        EXPECT_TRUE((!enabled(window, "serveButton"))) << "Can skip ready state";
        click(window, "readyButton"); click(window, "serveButton");
        EXPECT_TRUE((!enabled(window, "receiptButton"))) << "Receipt available before payment";
        click(window, "payButton");
        EXPECT_TRUE((!enabled(window, "payButton") && enabled(window, "receiptButton"))) << "Payment controls wrong";
        EXPECT_TRUE((!window.isWindowModified() && get<QLabel>(window, "errorLabel")->text().isEmpty())) << "Autosave status wrong";
        preview(window, "orders");
        click(window, "receiptButton");
        auto* dialog = get<QDialog>(window, "receiptDialog");
        expectedReceipt = get<QTextEdit>(*dialog, "receiptText")->toPlainText();
        EXPECT_TRUE((expectedReceipt.contains(QStringLiteral("738,00")) && expectedReceipt.contains(QStringLiteral("Цезарь")))) << "Receipt contents wrong";
        preview(*dialog, "receipt");
        const auto receiptPath = directory + QStringLiteral("/receipt.txt");
        bool fileChosen = false;
        QTimer::singleShot(0, [&] {
            auto* fileDialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (!fileDialog) return;
            fileChosen = true;
            fileDialog->selectFile(receiptPath);
            QMetaObject::invokeMethod(fileDialog, "accept", Qt::DirectConnection);
        });
        click(*dialog, "saveReceiptButton");
        EXPECT_TRUE((fileChosen)) << "Receipt file dialog not opened";
        QFile receiptFile(receiptPath);
        EXPECT_TRUE((receiptFile.open(QIODevice::ReadOnly))) << "Receipt file not saved";
        EXPECT_TRUE((receiptFile.readAll() == expectedReceipt.toUtf8())) << "Exported receipt differs from view";
        click(*dialog, "closeReceiptButton");
        window.close();
    }
    // Имитируем заказ старой версии: две одинаковые строки по одной порции.
    sql(path, QStringLiteral("UPDATE order_items SET quantity=1 WHERE order_id=1 AND line_index=1"));
    sql(path, QStringLiteral("INSERT INTO order_items SELECT order_id,2,menu_item_id,name,portion_description,unit_price_kopecks,1 FROM order_items WHERE order_id=1 AND line_index=1"));
    {
        MainWindow reopened(nullptr, path);
        EXPECT_TRUE((get<QTableWidget>(reopened, "menuTable")->rowCount() == 3)) << "Menu not restored";
        EXPECT_TRUE((get<QListWidget>(reopened, "orderList")->count() == 2)) << "Orders not restored";
        get<QListWidget>(reopened, "orderList")->setCurrentRow(0);
        EXPECT_TRUE((get<QTableWidget>(reopened, "orderLines")->rowCount() == 2
                && get<QTableWidget>(reopened, "orderLines")->item(1, 3)->text() == QStringLiteral("2"))) << "Legacy duplicates remain visible in GUI";
        EXPECT_TRUE((enabled(reopened, "receiptButton") && !enabled(reopened, "payButton"))) << "Paid state not restored";
        click(reopened, "receiptButton");
        auto* dialog = get<QDialog>(reopened, "receiptDialog");
        EXPECT_TRUE((get<QTextEdit>(*dialog, "receiptText")->toPlainText() == expectedReceipt)) << "Receipt changed after restart";
        click(*dialog, "closeReceiptButton");
    }

}

TEST_F(GuiTest, StorageFailures)
{
    MainWindow window(nullptr, path); window.show(); QApplication::processEvents();
    sql(path, QStringLiteral("CREATE TRIGGER reject_order BEFORE INSERT ON orders BEGIN SELECT RAISE(ABORT,'test failure'); END"));
    click(window, "createOrderButton");
    EXPECT_TRUE((window.isWindowModified() && enabled(window, "saveButton"))) << "Failed save not marked dirty";
    EXPECT_TRUE((get<QListWidget>(window, "orderList")->count() == 1)) << "Unsaved model lost";
    EXPECT_TRUE((load(path).getOrders().empty())) << "Failed save modified database";
    bool answered = false;
    answerClose(QStringLiteral("Остаться"), answered);
    EXPECT_TRUE((!window.close() && answered && window.isVisible())) << "Dirty close did not cancel";
    answered = false;
    answerClose(QStringLiteral("Сохранить"), answered);
    EXPECT_TRUE((!window.close() && answered)) << "Failed save on close was ignored";
    sql(path, QStringLiteral("DROP TRIGGER reject_order"));
    click(window, "saveButton");
    EXPECT_TRUE((!window.isWindowModified() && load(path).getOrders().size() == 1)) << "Save retry failed";
    sql(path, QStringLiteral("CREATE TRIGGER reject_order BEFORE INSERT ON orders BEGIN SELECT RAISE(ABORT,'test failure'); END"));
    click(window, "createOrderButton");
    answered = false;
    answerClose(QStringLiteral("Выйти без сохранения"), answered);
    EXPECT_TRUE((window.close() && answered && load(path).getOrders().size() == 1)) << "Discard changed saved data";

}

TEST_F(GuiTest, Startup)
{
    const auto emptyPath = directory + QStringLiteral("/empty.db");
    { DatabaseStorage storage(emptyPath); storage.open(); storage.initializeSchema(); }
    {
        MainWindow empty(nullptr, emptyPath);
        EXPECT_TRUE((get<QTableWidget>(empty, "menuTable")->rowCount() == 0)) << "Existing empty database was seeded";
        click(empty, "createOrderButton");
        EXPECT_TRUE((!enabled(empty, "addItemButton"))) << "Empty menu can add a row";
        tab(empty, 1); input(empty, "menuName", QStringLiteral("Бесплатная порция")); input(empty, "menuPrice", "0");
        click(empty, "saveMenuButton");
        EXPECT_TRUE((load(emptyPath).findMenuItem(1)->getPriceKopecks() == 0)) << "Cannot populate empty menu";
    }
    const auto brokenPath = directory + QStringLiteral("/broken.db");
    { QFile file(brokenPath); EXPECT_TRUE((file.open(QIODevice::WriteOnly))) << "Cannot create broken fixture"; file.write("not a database"); }
    MainWindow broken(nullptr, brokenPath);
    EXPECT_TRUE((!get<QTabWidget>(broken, "tabs")->isEnabled())) << "Broken database permits editing";
    EXPECT_TRUE((!get<QLabel>(broken, "errorLabel")->text().isEmpty())) << "Startup error hidden";
    { QFile file(brokenPath); EXPECT_TRUE((file.open(QIODevice::ReadOnly) && file.readAll() == "not a database")) << "Broken file overwritten"; }
    EXPECT_TRUE((QFile::remove(brokenPath) && QFile::copy(emptyPath, brokenPath))) << "Cannot replace temporary broken fixture";
    click(broken, "retryButton");
    EXPECT_TRUE((get<QTabWidget>(broken, "tabs")->isEnabled() && get<QLabel>(broken, "errorLabel")->text().isEmpty())) << "Open retry failed";

}
} // namespace
