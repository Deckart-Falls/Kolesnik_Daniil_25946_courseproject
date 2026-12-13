/**
 * @file
 * @brief Преобразование модели C++ в SQL и обратно, строгая проверка данных и транзакции.
 */

#include "databasestorage.h"

#include "../core/dish.h"
#include "../core/drink.h"
#include "../core/fixeddiscount.h"
#include "../core/percentagediscount.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

#include <algorithm>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {

// SQLite INTEGER является знаковым 64-битным числом; ID модели должны помещаться в его положительную часть.
constexpr auto maximumId = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

// Переводит ошибку Qt SQL в стандартное исключение, которое перехватывает вызывающий код.
[[noreturn]] void sqlError(const QString& message)
{
    throw std::runtime_error(message.toStdString());
}

// Выполняет уже подготовленный запрос с привязанными параметрами.
void execute(QSqlQuery& query)
{
    if (!query.exec()) sqlError(query.lastError().text());
}

// Подготавливает SQL с заполнителями ?, отделяя текст запроса от значений.
void prepare(QSqlQuery& query, const QString& sql)
{
    if (!query.prepare(sql)) sqlError(query.lastError().text());
}

// Выполняет служебный SQL, в котором нет пользовательских подстановок.
void executeSql(const QSqlDatabase& database, const QString& sql)
{
    QSqlQuery query(database);
    if (!query.exec(sql)) sqlError(query.lastError().text());
}

// Проверяет реальный тип QVariant: текст и NULL не должны молча превращаться в число.
std::int64_t integer(const QVariant& value)
{
    if (value.isNull() || (value.metaType().id() != QMetaType::LongLong && value.metaType().id() != QMetaType::Int)) {
        throw std::runtime_error("Ожидалось целое число в SQLite");
    }
    return value.toLongLong();
}

// Проверяет положительное значение и границы int перед сужающим преобразованием.
int positiveInt(const QVariant& value)
{
    const auto number = integer(value);
    if (number <= 0 || number > std::numeric_limits<int>::max()) throw std::runtime_error("Число вне диапазона int");
    return static_cast<int>(number);
}

// Восстанавливает положительный ID из проверенного знакового INTEGER.
std::uint64_t id(const QVariant& value)
{
    const auto number = integer(value);
    if (number <= 0) throw std::runtime_error("ID должен быть положительным");
    return static_cast<std::uint64_t>(number);
}

// Разрешает только целые 0 и 1, чтобы повреждённые значения не трактовались как true.
bool boolean(const QVariant& value)
{
    const auto number = integer(value);
    if (number != 0 && number != 1) throw std::runtime_error("Некорректное логическое значение");
    return number == 1;
}

// Отклоняет NULL и нетекстовые типы; содержимое строки дополнительно проверяют классы ядра.
QString string(const QVariant& value)
{
    if (value.isNull() || value.metaType().id() != QMetaType::QString) throw std::runtime_error("Ожидался текст в SQLite");
    return value.toString();
}

// Проверяет диапазон uint64_t и явно передаёт Qt знаковый 64-битный параметр.
QVariant sqlId(std::uint64_t value)
{
    if (value == 0 || value > maximumId) throw std::invalid_argument("ID не помещается в SQLite INTEGER");
    return QVariant::fromValue<qlonglong>(static_cast<qlonglong>(value));
}

// Читает одно целое значение из первой строки служебного запроса.
std::int64_t scalar(const QSqlDatabase& database, const QString& sql)
{
    QSqlQuery query(database);
    if (!query.exec(sql) || !query.next()) sqlError(QStringLiteral("Ошибка чтения SQLite: ") + query.lastError().text());
    return integer(query.value(0));
}

// RAII-обёртка: конструктор начинает транзакцию, а деструктор откатывает её без успешного commit().
class Transaction
{
public:
    explicit Transaction(QSqlDatabase& database) : database(database)
    {
        if (!database.transaction()) sqlError(database.lastError().text());
    }
    // Деструктор срабатывает и при исключении, поэтому незавершённая запись откатывается автоматически.
    ~Transaction() { if (!committed) database.rollback(); }
    // Подтверждает все изменения; признак committed меняется только после успеха SQLite.
    void commit()
    {
        if (!database.commit()) sqlError(database.lastError().text());
        committed = true;
    }
private:
    QSqlDatabase& database;
    bool committed = false;
};

// Преобразует enum в стабильное текстовое значение SQL, независимое от подписи в окне.
QString statusText(OrderStatus status)
{
    switch (status) {
    case OrderStatus::Created: return QStringLiteral("created");
    case OrderStatus::Preparing: return QStringLiteral("preparing");
    case OrderStatus::Ready: return QStringLiteral("ready");
    case OrderStatus::Served: return QStringLiteral("served");
    case OrderStatus::Cancelled: return QStringLiteral("cancelled");
    }
    throw std::invalid_argument("Неизвестный статус заказа");
}

// Выполняет обратное преобразование и отклоняет неизвестный статус.
OrderStatus readStatus(const QString& value)
{
    if (value == QStringLiteral("created")) return OrderStatus::Created;
    if (value == QStringLiteral("preparing")) return OrderStatus::Preparing;
    if (value == QStringLiteral("ready")) return OrderStatus::Ready;
    if (value == QStringLiteral("served")) return OrderStatus::Served;
    if (value == QStringLiteral("cancelled")) return OrderStatus::Cancelled;
    throw std::runtime_error("Неизвестный статус в SQLite");
}

// Сохраняет тип и параметр только известных конкретных стратегий; nullptr превращается в пару SQL NULL.
std::pair<QVariant, QVariant> discountValues(const Discount* discount)
{
    if (!discount) return {};
    if (dynamic_cast<const PercentageDiscount*>(discount)) return {QStringLiteral("percentage"), QVariant::fromValue<qlonglong>(discount->getValue())};
    if (dynamic_cast<const FixedDiscount*>(discount)) return {QStringLiteral("fixed"), QVariant::fromValue<qlonglong>(discount->getValue())};
    throw std::invalid_argument("Этот тип стратегии скидки не поддерживается хранилищем");
}

// Восстанавливает объект стратегии по типу и параметру из SQL.
std::unique_ptr<Discount> readDiscount(const QVariant& kind, const QVariant& value)
{
    if (kind.isNull() && value.isNull()) return nullptr;
    const auto type = string(kind);
    const auto amount = integer(value);
    if (type == QStringLiteral("percentage")) {
        if (amount < 0 || amount > 100) throw std::runtime_error("Некорректный процент скидки");
        return std::make_unique<PercentageDiscount>(static_cast<int>(amount));
    }
    if (type == QStringLiteral("fixed")) return std::make_unique<FixedDiscount>(amount);
    throw std::runtime_error("Неизвестный тип скидки в SQLite");
}

} // анонимное пространство имён

// Запоминает путь и уникальное имя соединения; фактическое открытие выполняет open().
DatabaseStorage::DatabaseStorage(QString path)
    : filePath(std::move(path)), connectionName(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    if (filePath.trimmed().isEmpty()) throw std::invalid_argument("Путь базы не должен быть пустым");
}

// Закрывает соединение при уничтожении объекта, в том числе при выходе по исключению.
DatabaseStorage::~DatabaseStorage() { close(); }
// Проверяет наличие действующего открытого соединения.
bool DatabaseStorage::isOpen() const { return database.isValid() && database.isOpen(); }

// Открывает SQLite, включает внешние ключи и проверяет целостность файла.
void DatabaseStorage::open()
{
    if (isOpen()) return;
    if (filePath != QStringLiteral(":memory:") && !QDir().mkpath(QFileInfo(filePath).absolutePath())) {
        throw std::runtime_error("Не удалось создать каталог базы");
    }
    database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    database.setDatabaseName(filePath);
    try {
        if (!database.open()) sqlError(database.lastError().text());
        // Проверка внешних ключей включается для каждого соединения отдельно.
        executeSql(database, QStringLiteral("PRAGMA foreign_keys = ON"));
        if (scalar(database, QStringLiteral("PRAGMA foreign_keys")) != 1) throw std::runtime_error("Внешние ключи не включены");
        QSqlQuery query(database);
        // Проверяем читаемость файла до загрузки объектов и любых изменений.
        if (!query.exec(QStringLiteral("PRAGMA quick_check")) || !query.next() || query.value(0).toString() != QStringLiteral("ok")) {
            throw std::runtime_error("Повреждённая или нечитаемая база SQLite");
        }
    }
    catch (...) { close(); throw; }
}

// Освобождает Qt-соединение и сбрасывает признак готовности схемы.
void DatabaseStorage::close()
{
    initialized = false;
    if (database.isValid()) database.close();
    // Сначала сбрасываем собственный дескриптор, затем удаляем соединение из реестра Qt.
    database = QSqlDatabase();
    if (QSqlDatabase::contains(connectionName)) QSqlDatabase::removeDatabase(connectionName);
}

// Создаёт схему только в пустой новой базе либо проверяет поддерживаемую версию.
void DatabaseStorage::initializeSchema()
{
    if (!isOpen()) throw std::logic_error("Сначала откройте базу");
    initialized = false;
    const auto version = scalar(database, QStringLiteral("PRAGMA user_version"));
    // Нулевая версия допустима только для пустой базы: чужие таблицы не перезаписываем.
    if (version == 0) {
        if (scalar(database, QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'")) != 0) {
            throw std::runtime_error("Неизвестная схема базы: данные не изменены");
        }
        QFile schema(QStringLiteral(":/database/schema.sql"));
        if (!schema.open(QIODevice::ReadOnly)) throw std::runtime_error("Ресурс схемы SQLite не найден");
        // Схема встроена ресурсом Qt. Здесь поддерживаются простые команды, разделённые точкой с запятой.
        const auto statements = QString::fromUtf8(schema.readAll()).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        Transaction transaction(database);
        for (const auto& statement : statements) if (!statement.trimmed().isEmpty()) executeSql(database, statement);
        executeSql(database, QStringLiteral("PRAGMA user_version = 1"));
        transaction.commit();
    }
    else if (version != 1) {
        throw std::runtime_error("Неподдерживаемая версия схемы SQLite");
    }
    // Запросы LIMIT 0 проверяют наличие необходимых таблиц и столбцов без чтения строк.
    executeSql(database, QStringLiteral("SELECT id,kind,name,price_kopecks,available,weight_grams,volume_ml,hot FROM menu_items LIMIT 0"));
    executeSql(database, QStringLiteral("SELECT id,table_number,created_at,status,paid,discount_kind,discount_value FROM orders LIMIT 0"));
    executeSql(database, QStringLiteral("SELECT order_id,line_index,menu_item_id,name,portion_description,unit_price_kopecks,quantity FROM order_items LIMIT 0"));
    readCounters();
    initialized = true;
}

// Запрещает операции до успешного открытия базы и проверки схемы.
void DatabaseStorage::requireReady() const
{
    if (!isOpen() || !initialized) throw std::logic_error("База не открыта или схема не инициализирована");
}

// Внутри текущей транзакции заменяет каталог и возвращает максимальный ID позиции.
std::uint64_t DatabaseStorage::writeMenu(const Menu& menu)
{
    // Замена каталога выполняется в транзакции публичного метода: ошибка вернёт прежние строки.
    executeSql(database, QStringLiteral("DELETE FROM menu_items"));
    QSqlQuery query(database);
    prepare(query, QStringLiteral("INSERT INTO menu_items VALUES (?,?,?,?,?,?,?,?)"));
    std::uint64_t maximum = 0;
    for (const auto* item : menu.getItems()) {
        query.bindValue(0, sqlId(item->getId()));
        query.bindValue(2, QString::fromStdString(item->getName()));
        query.bindValue(3, QVariant::fromValue<qlonglong>(item->getPriceKopecks()));
        query.bindValue(4, item->isAvailable() ? 1 : 0);
        // dynamic_cast определяет конкретный класс; неприменимые столбцы записываются как NULL.
        if (const auto* dish = dynamic_cast<const Dish*>(item)) {
            query.bindValue(1, QStringLiteral("dish"));
            query.bindValue(5, dish->getWeightGrams());
            query.bindValue(6, QVariant()); query.bindValue(7, QVariant());
        }
        else if (const auto* drink = dynamic_cast<const Drink*>(item)) {
            query.bindValue(1, QStringLiteral("drink"));
            query.bindValue(5, QVariant()); query.bindValue(6, drink->getVolumeMl());
            query.bindValue(7, drink->isHot() ? 1 : 0);
        }
        else throw std::invalid_argument("Неизвестный класс позиции меню");
        execute(query);
        maximum = std::max(maximum, item->getId());
    }
    return maximum;
}

// Внутренний шаг чтения позиций; создаёт конкретные объекты Dish и Drink.
Menu DatabaseStorage::readMenu()
{
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("SELECT id,kind,name,price_kopecks,available,weight_grams,volume_ml,hot FROM menu_items ORDER BY id"))) sqlError(query.lastError().text());
    Menu menu;
    while (query.next()) {
        const auto itemId = id(query.value(0));
        const auto kind = string(query.value(1));
        const auto name = string(query.value(2)).toStdString();
        const auto price = integer(query.value(3));
        // Каждое значение проходит строгую проверку типа; конструктор затем проверяет правила предметной области.
        const auto available = boolean(query.value(4));
        if (kind == QStringLiteral("dish")) {
            if (!query.isNull(6) || !query.isNull(7)) throw std::runtime_error("Лишние поля блюда");
            menu.addItem(std::make_unique<Dish>(itemId, name, price, available, positiveInt(query.value(5))));
        }
        else if (kind == QStringLiteral("drink")) {
            if (!query.isNull(5)) throw std::runtime_error("Лишние поля напитка");
            menu.addItem(std::make_unique<Drink>(itemId, name, price, available, positiveInt(query.value(6)), boolean(query.value(7))));
        }
        else throw std::runtime_error("Неизвестный тип позиции в SQLite");
    }
    if (query.lastError().isValid()) sqlError(query.lastError().text());
    return menu;
}

// Заменяет историю и возвращает максимальные ID заказа и исторической позиции меню.
std::pair<std::uint64_t, std::uint64_t> DatabaseStorage::writeOrders(const std::vector<Order>& orders)
{
    // Сначала удаляем дочерние строки, затем заголовки заказов, соблюдая внешние ключи.
    executeSql(database, QStringLiteral("DELETE FROM order_items"));
    executeSql(database, QStringLiteral("DELETE FROM orders"));
    QSqlQuery header(database), line(database);
    prepare(header, QStringLiteral("INSERT INTO orders VALUES (?,?,?,?,?,?,?)"));
    prepare(line, QStringLiteral("INSERT INTO order_items VALUES (?,?,?,?,?,?,?)"));
    std::uint64_t maxOrder = 0, maxMenu = 0;
    for (const auto& order : orders) {
        if (order.getStatus() != OrderStatus::Created && order.getStatus() != OrderStatus::Cancelled && order.getItems().empty()) {
            throw std::invalid_argument("Пустой заказ в работе");
        }
        order.getTotalKopecks();
        const auto discount = discountValues(order.getDiscount());
        header.bindValue(0, sqlId(order.getId())); header.bindValue(1, order.getTableNumber());
        header.bindValue(2, QVariant::fromValue<qlonglong>(order.getCreatedAtUnixSeconds()));
        header.bindValue(3, statusText(order.getStatus())); header.bindValue(4, order.isPaid() ? 1 : 0);
        header.bindValue(5, discount.first); header.bindValue(6, discount.second);
        execute(header);
        std::int64_t index = 0;
        for (const auto& item : order.getItems()) {
            line.bindValue(0, sqlId(order.getId())); line.bindValue(1, QVariant::fromValue<qlonglong>(index++));
            // В историю пишем снимок строки, поэтому изменение текущего меню не затронет заказ.
            line.bindValue(2, sqlId(item.getMenuItemId())); line.bindValue(3, QString::fromStdString(item.getName()));
            line.bindValue(4, QString::fromStdString(item.getPortionDescription()));
            line.bindValue(5, QVariant::fromValue<qlonglong>(item.getUnitPriceKopecks())); line.bindValue(6, item.getQuantity());
            execute(line);
            maxMenu = std::max(maxMenu, item.getMenuItemId());
        }
        maxOrder = std::max(maxOrder, order.getId());
    }
    return {maxOrder, maxMenu};
}

// Внутренний шаг чтения истории с проверкой внешних ключей и последовательности строк.
std::vector<Order> DatabaseStorage::readOrders()
{
    QSqlQuery integrity(database);
    if (!integrity.exec(QStringLiteral("PRAGMA foreign_key_check"))) sqlError(integrity.lastError().text());
    // Любая строка результата foreign_key_check означает нарушенную связь и прерывает загрузку.
    if (integrity.next()) throw std::runtime_error("Нарушена связь заказа и строк");
    integrity.finish();
    QSqlQuery header(database);
    if (!header.exec(QStringLiteral("SELECT id,table_number,created_at,status,paid,discount_kind,discount_value FROM orders ORDER BY id"))) sqlError(header.lastError().text());
    std::vector<Order> orders;
    while (header.next()) {
        const auto orderId = id(header.value(0));
        QSqlQuery line(database);
        prepare(line, QStringLiteral("SELECT line_index,menu_item_id,name,portion_description,unit_price_kopecks,quantity FROM order_items WHERE order_id=? ORDER BY line_index"));
        line.bindValue(0, sqlId(orderId)); execute(line);
        std::vector<OrderItem> items;
        while (line.next()) {
            // Индексы строк обязаны идти с нуля без пропусков: так сохраняется порядок заказа.
            if (integer(line.value(0)) != static_cast<std::int64_t>(items.size())) throw std::runtime_error("Нарушен порядок строк заказа");
            items.push_back(OrderItem::restore(id(line.value(1)), string(line.value(2)).toStdString(),
                            string(line.value(3)).toStdString(), integer(line.value(4)), positiveInt(line.value(5))));
        }
        if (line.lastError().isValid()) sqlError(line.lastError().text());
        orders.push_back(Order::restore(orderId, positiveInt(header.value(1)), integer(header.value(2)),
                         std::move(items), readStatus(string(header.value(3))), boolean(header.value(4)),
                         readDiscount(header.value(5), header.value(6))));
    }
    if (header.lastError().isValid()) sqlError(header.lastError().text());
    return orders;
}

// Записывает nextId - 1 как last_id; onlyIncrease запрещает уменьшение счётчика.
void DatabaseStorage::setCounter(const QString& name, std::uint64_t nextId, bool onlyIncrease)
{
    if (nextId == 0 || nextId > maximumId + 1) throw std::invalid_argument("Некорректный счётчик ID");
    QSqlQuery query(database);
    prepare(query, onlyIncrease ? QStringLiteral("UPDATE id_counters SET last_id=MAX(last_id,?) WHERE name=?")
                               : QStringLiteral("UPDATE id_counters SET last_id=? WHERE name=?"));
    // Храним последний выданный ID, чтобы даже исчерпанный следующий ID помещался в SQLite.
    query.bindValue(0, QVariant::fromValue<qlonglong>(static_cast<qlonglong>(nextId - 1)));
    query.bindValue(1, name); execute(query);
    if (query.numRowsAffected() != 1) throw std::runtime_error("Счётчик ID отсутствует в базе");
}

// Читает два обязательных счётчика и возвращает следующие ID меню и заказа.
std::pair<std::uint64_t, std::uint64_t> DatabaseStorage::readCounters()
{
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("SELECT name,last_id FROM id_counters ORDER BY name"))) sqlError(query.lastError().text());
    std::uint64_t menu = 0, order = 0;
    while (query.next()) {
        const auto name = string(query.value(0));
        const auto last = integer(query.value(1));
        if (last < 0) throw std::runtime_error("Отрицательный счётчик ID");
        const auto next = static_cast<std::uint64_t>(last) + 1;
        if (name == QStringLiteral("menu") && menu == 0) menu = next;
        else if (name == QStringLiteral("order") && order == 0) order = next;
        else throw std::runtime_error("Неизвестный или повторный счётчик ID");
    }
    if (query.lastError().isValid()) sqlError(query.lastError().text());
    if (menu == 0 || order == 0) throw std::runtime_error("Счётчики ID отсутствуют");
    return {menu, order};
}

// Сохраняет каталог в транзакции и увеличивает счётчик ID без уменьшения прежнего значения.
void DatabaseStorage::saveMenu(const Menu& menu)
{
    requireReady(); Transaction transaction(database);
    setCounter(QStringLiteral("menu"), writeMenu(menu) + 1, true);
    transaction.commit();
}

// Восстанавливает каталог из согласованного снимка базы.
Menu DatabaseStorage::loadMenu()
{
    requireReady(); Transaction transaction(database);
    auto menu = readMenu(); transaction.commit(); return menu;
}

// Сохраняет историю в транзакции и учитывает ID позиций, оставшихся только в заказах.
void DatabaseStorage::saveOrders(const std::vector<Order>& orders)
{
    requireReady(); Transaction transaction(database);
    const auto maximum = writeOrders(orders);
    setCounter(QStringLiteral("order"), maximum.first + 1, true);
    setCounter(QStringLiteral("menu"), maximum.second + 1, true);
    transaction.commit();
}

// Восстанавливает заказы вместе со строками, скидками, статусами и оплатой.
std::vector<Order> DatabaseStorage::loadOrders()
{
    requireReady(); Transaction transaction(database);
    auto orders = readOrders(); transaction.commit(); return orders;
}

// Атомарно сохраняет меню, заказы и точные счётчики всей модели.
void DatabaseStorage::saveCafe(const CafeService& cafe)
{
    requireReady(); Transaction transaction(database);
    // Каталог, история и счётчики записываются в одной транзакции, а не отдельными независимыми сохранениями.
    const auto menuMaximum = writeMenu(cafe.getMenu());
    const auto orderMaximum = writeOrders(cafe.getOrders());
    if (cafe.getNextMenuItemId() <= std::max(menuMaximum, orderMaximum.second) || cafe.getNextOrderId() <= orderMaximum.first) {
        throw std::invalid_argument("Счётчик ID меньше сохранённых данных");
    }
    setCounter(QStringLiteral("menu"), cafe.getNextMenuItemId(), false);
    setCounter(QStringLiteral("order"), cafe.getNextOrderId(), false);
    transaction.commit();
}

// Читает и проверяет модель отдельно; при ошибке исходный CafeService остаётся прежним.
void DatabaseStorage::loadCafe(CafeService& cafe)
{
    requireReady(); Transaction transaction(database);
    auto menu = readMenu(); auto orders = readOrders(); const auto counters = readCounters();
    // Проверяем всю новую модель отдельно; ошибочная загрузка не затрагивает текущую.
    CafeService loaded;
    loaded.replaceData(std::move(menu), std::move(orders), counters.first, counters.second);
    transaction.commit();
    cafe = std::move(loaded);
}
