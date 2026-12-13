-- Текущий каталог блюд и напитков
-- CHECK проверяет диапазоны и сочетания полей независимо от проверок классов C++
CREATE TABLE menu_items (
    id INTEGER PRIMARY KEY CHECK(id > 0),
    -- Тип определяет, какие специальные поля должны содержать значения
    kind TEXT NOT NULL CHECK(kind IN ('dish','drink')),
    name TEXT NOT NULL CHECK(typeof(name) = 'text' AND length(trim(name)) > 0),
    -- Все денежные значения хранятся целыми копейками
    price_kopecks INTEGER NOT NULL CHECK(typeof(price_kopecks) = 'integer' AND price_kopecks >= 0),
    available INTEGER NOT NULL CHECK(available IN (0,1)),
    -- Для блюда заполнена масса, для напитка объём и признак горячей подачи
    weight_grams INTEGER,
    volume_ml INTEGER,
    hot INTEGER,
    -- NULL в неприменимых полях исключает смешение характеристик блюда и напитка
    CHECK((kind = 'dish' AND typeof(weight_grams) = 'integer' AND weight_grams BETWEEN 1 AND 2147483647
           AND volume_ml IS NULL AND hot IS NULL)
       OR (kind = 'drink' AND weight_grams IS NULL AND typeof(volume_ml) = 'integer'
           AND volume_ml BETWEEN 1 AND 2147483647 AND hot IS NOT NULL AND hot IN (0,1)))
);
-- Заголовки заказов
-- Состав хранится отдельно, а итоговая сумма рассчитывается моделью по строкам и скидке
CREATE TABLE orders (
    id INTEGER PRIMARY KEY CHECK(id > 0),
    table_number INTEGER NOT NULL CHECK(typeof(table_number) = 'integer' AND table_number BETWEEN 1 AND 2147483647),
    -- Время создания в секундах от начала эпохи Unix
    created_at INTEGER NOT NULL CHECK(typeof(created_at) = 'integer' AND created_at >= 0),
    status TEXT NOT NULL CHECK(status IN ('created','preparing','ready','served','cancelled')),
    -- Оплата - отдельный признак, допустимый только для выданного заказа
    paid INTEGER NOT NULL CHECK(paid IN (0,1) AND (paid = 0 OR status = 'served')),
    -- Тип стратегии и её параметр - процент либо сумма в копейках
    -- Пара NULL означает отсутствие скидки
    discount_kind TEXT,
    discount_value INTEGER,
    CHECK((discount_kind IS NULL AND discount_value IS NULL)
       OR (discount_kind IS NOT NULL AND typeof(discount_value) = 'integer'
           AND ((discount_kind = 'percentage' AND discount_value BETWEEN 0 AND 100)
             OR (discount_kind = 'fixed' AND discount_value >= 0))))
);
-- Исторические снимки строк заказов
-- Связь с orders обязательна, а ссылка на текущее menu_items намеренно не требуется
CREATE TABLE order_items (
    -- При удалении заголовка заказа его строки удаляются каскадно
    order_id INTEGER NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    -- Позиция строки внутри конкретного заказа, начиная с нуля
    line_index INTEGER NOT NULL CHECK(typeof(line_index) = 'integer' AND line_index >= 0),
    -- ID исходной позиции сохраняется даже после её удаления из текущего каталога
    menu_item_id INTEGER NOT NULL CHECK(typeof(menu_item_id) = 'integer' AND menu_item_id > 0),
    name TEXT NOT NULL CHECK(typeof(name) = 'text' AND length(trim(name)) > 0),
    portion_description TEXT NOT NULL CHECK(typeof(portion_description) = 'text' AND length(trim(portion_description)) > 0),
    -- Собственные название, порция и цена сохраняют историю при изменении меню
    unit_price_kopecks INTEGER NOT NULL CHECK(typeof(unit_price_kopecks) = 'integer' AND unit_price_kopecks >= 0),
    quantity INTEGER NOT NULL CHECK(typeof(quantity) = 'integer' AND quantity BETWEEN 1 AND 2147483647),
    -- Проверка до умножения не допускает переполнение стоимости строки
    CHECK(unit_price_kopecks <= 9223372036854775807 / quantity),
    -- Составной ключ сохраняет уникальность индекса внутри каждого заказа
    PRIMARY KEY(order_id, line_index)
);
-- Последние выданные ID, включая удалённые записи
-- Хранение счётчиков предотвращает повторную выдачу исторических идентификаторов
CREATE TABLE id_counters (
    name TEXT PRIMARY KEY CHECK(name IN ('menu','order')),
    last_id INTEGER NOT NULL CHECK(typeof(last_id) = 'integer' AND last_id >= 0)
);
-- Нулевой последний ID означает, что первый выдаваемый ID равен единице
INSERT INTO id_counters VALUES ('menu',0),('order',0);
