/**
 * @file
 * @brief Создание интерфейса Qt Widgets, обработка сигналов, обновление представления и сохранение.
 */

#include "MainWindow.h"
#include "../core/dish.h"
#include "../core/drink.h"
#include "../core/fixeddiscount.h"
#include "../core/percentagediscount.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <limits>
#include <memory>
#include <stdexcept>

namespace {
// Формат суммы для поля ввода: копейки превращаются в рубли и две цифры после запятой.
QString moneyInput(std::int64_t value)
{
    return QStringLiteral("%1,%2").arg(static_cast<qlonglong>(value / 100))
        .arg(static_cast<qlonglong>(value % 100), 2, 10, QLatin1Char('0'));
}
// Добавляет обозначение валюты к тому же точному целочисленному формату.
QString money(std::int64_t value) { return moneyInput(value) + QStringLiteral(" ₽"); }

// Преобразуем ввод сразу в целые копейки, без double и округления.
std::int64_t parseMoney(const QString& input)
{
    static const QRegularExpression format(QStringLiteral("^([0-9]+)(?:[.,]([0-9]{1,2}))?$"));
    const auto match = format.match(input.trimmed());
    if (!match.hasMatch()) throw std::invalid_argument("Введите неотрицательную сумму: например, 150,50");
    bool valid = false;
    const auto rubles = match.captured(1).toULongLong(&valid);
    // Одна цифра дробной части дополняется справа нулём: «1,5» означает 150 копеек.
    const auto fraction = match.captured(2).leftJustified(2, QLatin1Char('0')).toUInt();
    const auto maximum = static_cast<qulonglong>(std::numeric_limits<std::int64_t>::max());
    // Проверяем предел до rubles * 100, чтобы избежать переполнения при вводе большой суммы.
    if (!valid || rubles > (maximum - fraction) / 100) throw std::overflow_error("Слишком большая сумма");
    return static_cast<std::int64_t>(rubles * 100 + fraction);
}
// Переводит внутренний enum в русскую подпись для пользователя.
QString statusName(OrderStatus status)
{
    switch (status) {
    case OrderStatus::Created: return QStringLiteral("Создан");
    case OrderStatus::Preparing: return QStringLiteral("Готовится");
    case OrderStatus::Ready: return QStringLiteral("Готов");
    case OrderStatus::Served: return QStringLiteral("Выдан");
    case OrderStatus::Cancelled: return QStringLiteral("Отменён");
    }
    return {};
}
// Создаёт кнопку с родителем и постоянным objectName для поиска виджета.
QPushButton* button(const QString& text, const char* name, QWidget* parent)
{
    auto* result = new QPushButton(text, parent);
    result->setObjectName(QString::fromLatin1(name));
    return result;
}
// Настраивает таблицу для выбора целой строки; изменение данных выполняется отдельными полями формы.
void setupTable(QTableWidget* table, const QStringList& headings)
{
    table->setColumnCount(headings.size());
    table->setHorizontalHeaderLabels(headings);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
}
// Передаёт новую ячейку во владение QTableWidget.
void cell(QTableWidget* table, int row, int column, const QString& value)
{
    table->setItem(row, column, new QTableWidgetItem(value));
}
} // анонимное пространство имён

// Создаёт виджеты, соединяет сигналы с обработчиками и загружает модель из SQLite.
MainWindow::MainWindow(QWidget* parent, QString path)
    : QMainWindow(parent), storage(path), databasePath(QFileInfo(path).absoluteFilePath())
{
    setWindowTitle(QStringLiteral("Учёт заказов в кафе[*]"));
    resize(1180, 780);
    // Qt владеет дочерними виджетами; компоновщики раскладывают их при изменении размера окна.
    auto* content = new QWidget(this);
    setCentralWidget(content);
    auto* layout = new QVBoxLayout(content);
    // Верхняя панель показывает базу и даёт повторить открытие или сохранение.
    auto* storageBar = new QHBoxLayout;
    databaseStatus = new QLabel(content);
    databaseStatus->setObjectName(QStringLiteral("databaseStatus"));
    databaseStatus->setTextFormat(Qt::PlainText);
    databaseStatus->setWordWrap(true);
    databaseStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    saveButton = button(QStringLiteral("Сохранить"), "saveButton", content);
    retryButton = button(QStringLiteral("Повторить открытие"), "retryButton", content);
    storageBar->addWidget(databaseStatus, 1);
    storageBar->addWidget(saveButton);
    storageBar->addWidget(retryButton);
    layout->addLayout(storageBar);
    errorLabel = new QLabel(content);
    errorLabel->setObjectName(QStringLiteral("errorLabel"));
    errorLabel->setTextFormat(Qt::PlainText);
    errorLabel->setWordWrap(true);
    errorLabel->setStyleSheet(QStringLiteral("color: #b3261e; padding: 6px;"));
    layout->addWidget(errorLabel);
    tabs = new QTabWidget(content);
    tabs->setObjectName(QStringLiteral("tabs"));
    layout->addWidget(tabs, 1);
    // Сначала создаём все виджеты, затем разрешаем загрузке обновлять их содержимое.
    buildOrdersTab();
    buildMenuTab();
    connect(saveButton, &QPushButton::clicked, this, [this] { saveCurrent(); });
    connect(retryButton, &QPushButton::clicked, this, [this] { openStorage(); });
    openStorage();
}

// Строит вкладку заказов и подключает действия над составом, скидкой, статусами и оплатой.
void MainWindow::buildOrdersTab()
{
    auto* tab = new QWidget(tabs);
    auto* layout = new QHBoxLayout(tab);
    auto* splitter = new QSplitter(tab);
    layout->addWidget(splitter);
    // Левая часть вкладки содержит список заказов и создание заказа для стола.
    auto* left = new QWidget(splitter);
    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->addWidget(new QLabel(QStringLiteral("Заказы — выберите для просмотра"), left));
    orderList = new QListWidget(left);
    orderList->setObjectName(QStringLiteral("orderList"));
    leftLayout->addWidget(orderList, 1);
    auto* newOrderRow = new QHBoxLayout;
    tableNumber = new QSpinBox(left);
    tableNumber->setObjectName(QStringLiteral("tableNumber"));
    tableNumber->setRange(1, std::numeric_limits<int>::max());
    tableNumber->setPrefix(QStringLiteral("Столик "));
    auto* create = button(QStringLiteral("Создать заказ"), "createOrderButton", left);
    newOrderRow->addWidget(tableNumber);
    newOrderRow->addWidget(create);
    leftLayout->addLayout(newOrderRow);
    // Правая часть показывает выбранный заказ и элементы управления его составом.
    auto* right = new QWidget(splitter);
    auto* rightLayout = new QVBoxLayout(right);
    orderDetails = new QLabel(right);
    orderDetails->setObjectName(QStringLiteral("orderDetails"));
    orderDetails->setWordWrap(true);
    rightLayout->addWidget(orderDetails);
    auto* addRow = new QHBoxLayout;
    itemSelector = new QComboBox(right);
    itemSelector->setObjectName(QStringLiteral("itemSelector"));
    itemSelector->setMinimumContentsLength(18);
    itemSelector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    addQuantity = new QSpinBox(right);
    addQuantity->setObjectName(QStringLiteral("addQuantity"));
    addQuantity->setRange(1, std::numeric_limits<int>::max());
    addQuantity->setSuffix(QStringLiteral(" шт."));
    addItemButton = button(QStringLiteral("Добавить"), "addItemButton", right);
    addRow->addWidget(itemSelector, 1);
    addRow->addWidget(addQuantity);
    addRow->addWidget(addItemButton);
    rightLayout->addLayout(addRow);
    itemDetails = new QLabel(right);
    itemDetails->setObjectName(QStringLiteral("itemDetails"));
    itemDetails->setTextFormat(Qt::PlainText);
    itemDetails->setWordWrap(true);
    rightLayout->addWidget(itemDetails);
    orderLines = new QTableWidget(right);
    orderLines->setObjectName(QStringLiteral("orderLines"));
    setupTable(orderLines, {QStringLiteral("Позиция"), QStringLiteral("Порция"), QStringLiteral("Цена"),
                           QStringLiteral("Кол-во"), QStringLiteral("Сумма")});
    rightLayout->addWidget(orderLines, 1);
    // Изменение количества и удаление относятся к выделенной строке, а не ко всему меню.
    auto* editRow = new QHBoxLayout;
    lineQuantity = new QSpinBox(right);
    lineQuantity->setObjectName(QStringLiteral("lineQuantity"));
    lineQuantity->setRange(1, std::numeric_limits<int>::max());
    changeQuantityButton = button(QStringLiteral("Изменить количество"), "changeQuantityButton", right);
    removeLineButton = button(QStringLiteral("Удалить строку"), "removeLineButton", right);
    editRow->addWidget(lineQuantity);
    editRow->addWidget(changeQuantityButton);
    editRow->addWidget(removeLineButton);
    editRow->addStretch();
    rightLayout->addLayout(editRow);
    // Форма выбирает объект стратегии; формулы расчёта остаются в классах скидок.
    auto* discountRow = new QHBoxLayout;
    discountRow->addWidget(new QLabel(QStringLiteral("Скидка:"), right));
    discountType = new QComboBox(right);
    discountType->setObjectName(QStringLiteral("discountType"));
    discountType->addItems({QStringLiteral("Нет"), QStringLiteral("Процент, %"), QStringLiteral("Сумма, руб.")});
    discountValue = new QLineEdit(right);
    discountValue->setObjectName(QStringLiteral("discountValue"));
    discountValue->setMaximumWidth(150);
    applyDiscountButton = button(QStringLiteral("Применить"), "applyDiscountButton", right);
    discountRow->addWidget(discountType);
    discountRow->addWidget(discountValue);
    discountRow->addWidget(applyDiscountButton);
    discountRow->addStretch();
    rightLayout->addLayout(discountRow);
    totals = new QLabel(right);
    totals->setObjectName(QStringLiteral("totals"));
    totals->setWordWrap(true);
    rightLayout->addWidget(totals);
    auto* actions = new QHBoxLayout;
    prepareButton = button(QStringLiteral("Готовить"), "prepareButton", right);
    readyButton = button(QStringLiteral("Готов"), "readyButton", right);
    serveButton = button(QStringLiteral("Выдать"), "serveButton", right);
    payButton = button(QStringLiteral("Оплатить"), "payButton", right);
    cancelButton = button(QStringLiteral("Отменить заказ"), "cancelButton", right);
    receiptButton = button(QStringLiteral("Чек"), "receiptButton", right);
    for (auto* action : {prepareButton, readyButton, serveButton, payButton, cancelButton, receiptButton}) actions->addWidget(action);
    rightLayout->addLayout(actions);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    tabs->addTab(tab, QStringLiteral("Заказы"));
    // connect связывает сигнал Qt с лямбдой; [this] даёт доступ к полям текущего окна.
    connect(create, &QPushButton::clicked, this, [this] {
        change([this] { selectedOrderId = cafe.createOrder(tableNumber->value()); });
    });
    connect(orderList, &QListWidget::currentRowChanged, this, [this] {
        const auto* item = orderList->currentItem();
        // Надпись списка может меняться, поэтому выбранный заказ определяем по сохранённому ID.
        selectedOrderId = item ? item->data(Qt::UserRole).toULongLong() : 0;
        refreshOrder();
    });
    connect(itemSelector, &QComboBox::currentIndexChanged, this, [this] { showMenuItem(); });
    connect(addItemButton, &QPushButton::clicked, this, [this] {
        change([this] { cafe.addItemToOrder(selectedOrderId, itemSelector->currentData().toULongLong(), addQuantity->value()); });
    });
    // Смена выделения управляет доступностью редактирования и заполняет поле количества.
    connect(orderLines, &QTableWidget::itemSelectionChanged, this, [this] {
        const auto* order = cafe.findOrder(selectedOrderId);
        const int row = orderLines->currentRow();
        const bool selected = order && row >= 0 && row < static_cast<int>(order->getItems().size());
        const bool editable = selected && order->getStatus() == OrderStatus::Created;
        changeQuantityButton->setEnabled(editable);
        removeLineButton->setEnabled(editable);
        lineQuantity->setEnabled(editable);
        if (selected) lineQuantity->setValue(order->getItems()[static_cast<std::size_t>(row)].getQuantity());
    });
    connect(changeQuantityButton, &QPushButton::clicked, this, [this] {
        change([this] { currentOrder().changeQuantity(selectedLine(), lineQuantity->value()); });
    });
    connect(removeLineButton, &QPushButton::clicked, this, [this] {
        change([this] { currentOrder().removeItem(selectedLine()); });
    });
    connect(discountType, &QComboBox::currentIndexChanged, this, [this] {
        const auto* order = cafe.findOrder(selectedOrderId);
        discountValue->setEnabled(order && order->getStatus() == OrderStatus::Created && discountType->currentIndex() != 0);
        discountValue->setPlaceholderText(discountType->currentIndex() == 1 ? QStringLiteral("0–100") : QStringLiteral("150,50"));
    });
    // Создаём выбранную стратегию и передаём владение заказу через unique_ptr.
    connect(applyDiscountButton, &QPushButton::clicked, this, [this] {
        change([this] {
            if (discountType->currentIndex() == 0) currentOrder().clearDiscount();
            else if (discountType->currentIndex() == 1) {
                static const QRegularExpression digits(QStringLiteral("^[0-9]{1,3}$"));
                const auto value = discountValue->text().trimmed();
                if (!digits.match(value).hasMatch()) throw std::invalid_argument("Процент скидки — целое число от 0 до 100");
                currentOrder().setDiscount(std::make_unique<PercentageDiscount>(value.toInt()));
            }
            else currentOrder().setDiscount(std::make_unique<FixedDiscount>(parseMoney(discountValue->text())));
        });
    });
    // Кнопки запрашивают переходы у Order; сам класс повторно проверяет допустимость операции.
    connect(prepareButton, &QPushButton::clicked, this, [this] { change([this] { currentOrder().startPreparing(); }); });
    connect(readyButton, &QPushButton::clicked, this, [this] { change([this] { currentOrder().markReady(); }); });
    connect(serveButton, &QPushButton::clicked, this, [this] { change([this] { currentOrder().markServed(); }); });
    connect(payButton, &QPushButton::clicked, this, [this] { change([this] { currentOrder().markPaid(); }); });
    connect(cancelButton, &QPushButton::clicked, this, [this] { change([this] { currentOrder().cancel(); }); });
    connect(receiptButton, &QPushButton::clicked, this, [this] { showReceipt(); });
}

// Строит каталог и форму добавления/редактирования блюд и напитков.
void MainWindow::buildMenuTab()
{
    auto* tab = new QWidget(tabs);
    auto* layout = new QVBoxLayout(tab);
    auto* hint = new QLabel(QStringLiteral("Выберите позицию для изменения или нажмите «Новая позиция». Старые заказы сохраняют прежние цены."), tab);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    menuTable = new QTableWidget(tab);
    menuTable->setObjectName(QStringLiteral("menuTable"));
    setupTable(menuTable, {QStringLiteral("ID"), QStringLiteral("Название"), QStringLiteral("Тип"),
                          QStringLiteral("Цена"), QStringLiteral("Порция"), QStringLiteral("Доступность")});
    layout->addWidget(menuTable, 1);
    // Форма объединяет общие поля позиции и специальные поля блюда/напитка.
    auto* form = new QFormLayout;
    menuType = new QComboBox(tab);
    menuType->setObjectName(QStringLiteral("menuType"));
    menuType->addItems({QStringLiteral("Блюдо"), QStringLiteral("Напиток")});
    menuName = new QLineEdit(tab);
    menuName->setObjectName(QStringLiteral("menuName"));
    menuPrice = new QLineEdit(QStringLiteral("0,00"), tab);
    menuPrice->setObjectName(QStringLiteral("menuPrice"));
    menuPortion = new QSpinBox(tab);
    menuPortion->setObjectName(QStringLiteral("menuPortion"));
    menuPortion->setRange(1, std::numeric_limits<int>::max());
    menuPortion->setValue(250);
    portionLabel = new QLabel(QStringLiteral("Масса, г:"), tab);
    menuAvailable = new QCheckBox(QStringLiteral("Можно заказать"), tab);
    menuAvailable->setObjectName(QStringLiteral("menuAvailable"));
    menuAvailable->setChecked(true);
    menuHot = new QCheckBox(QStringLiteral("Горячий напиток"), tab);
    menuHot->setObjectName(QStringLiteral("menuHot"));
    menuHot->setEnabled(false);
    form->addRow(QStringLiteral("Тип:"), menuType);
    form->addRow(QStringLiteral("Название:"), menuName);
    form->addRow(QStringLiteral("Цена, руб.:"), menuPrice);
    form->addRow(portionLabel, menuPortion);
    form->addRow(menuAvailable);
    form->addRow(menuHot);
    layout->addLayout(form);
    auto* actions = new QHBoxLayout;
    auto* create = button(QStringLiteral("Новая позиция"), "newMenuButton", tab);
    saveMenuButton = button(QStringLiteral("Добавить в меню"), "saveMenuButton", tab);
    removeMenuButton = button(QStringLiteral("Удалить из меню"), "removeMenuButton", tab);
    actions->addWidget(create);
    actions->addWidget(saveMenuButton);
    actions->addWidget(removeMenuButton);
    actions->addStretch();
    layout->addLayout(actions);
    tabs->addTab(tab, QStringLiteral("Меню"));
    // Тип позиции определяет смысл поля порции и доступность признака горячей подачи.
    connect(menuType, &QComboBox::currentIndexChanged, this, [this](int index) {
        portionLabel->setText(index == 0 ? QStringLiteral("Масса, г:") : QStringLiteral("Объём, мл:"));
        menuHot->setEnabled(index == 1);
    });
    connect(menuTable, &QTableWidget::itemSelectionChanged, this, [this] { editMenuItem(); });
    connect(create, &QPushButton::clicked, this, [this] { resetMenuEditor(); });
    connect(saveMenuButton, &QPushButton::clicked, this, [this] { saveMenuItem(); });
    connect(removeMenuButton, &QPushButton::clicked, this, [this] {
        change([this] { cafe.removeMenuItem(selectedMenuId); selectedMenuId = 0; });
        if (selectedMenuId == 0) resetMenuEditor();
    });
}

// Открывает базу, загружает модель и заполняет демонстрационное меню только для нового файла.
void MainWindow::openStorage()
{
    try {
        // Наличие файла проверяем до open(): SQLite может создать отсутствующий файл автоматически.
        const bool newFile = !QFileInfo::exists(databasePath);
        storage.open();
        storage.initializeSchema();
        // Читаем во временную модель; действующая модель заменится только после полного успеха.
        CafeService loaded;
        storage.loadCafe(loaded);
        // Примерное меню создаётся только для нового файла, а не для намеренно очищенного каталога.
        if (newFile) {
            loaded.createDish("Цезарь", 32000, true, 250);
            loaded.createDish("Томатный суп", 24550, true, 300);
            loaded.createDrink("Капучино", 18000, true, 250, true);
            loaded.createDrink("Лимонад", 16000, false, 400, false);
            storage.saveCafe(loaded);
        }
        cafe = std::move(loaded);
        ready = true;
        dirty = false;
        selectedOrderId = cafe.getOrders().empty() ? 0 : cafe.getOrders().back().getId();
        selectedMenuId = 0;
        errorLabel->clear();
        resetMenuEditor();
    }
    catch (const std::exception& error) {
        ready = false;
        storage.close();
        reportError(QStringLiteral("Не удалось открыть базу: ") + QString::fromUtf8(error.what()));
    }
    refreshAll();
}

// Пытается сохранить модель; при ошибке оставляет dirty и возможность повтора.
bool MainWindow::saveCurrent()
{
    if (!ready) return false;
    try {
        storage.saveCafe(cafe);
        dirty = false;
        errorLabel->clear();
    }
    catch (const std::exception& error) {
        // Ошибка записи не уничтожает изменения в памяти: пользователь может повторить сохранение.
        dirty = true;
        reportError(QStringLiteral("Изменения не сохранены. Повторите сохранение: ") + QString::fromUtf8(error.what()));
    }
    databaseStatus->setText((dirty ? QStringLiteral("НЕ СОХРАНЕНО · ") : QStringLiteral("Сохранено · ")) + databasePath);
    saveButton->setEnabled(dirty);
    setWindowModified(dirty);
    return !dirty;
}

// Общая обёртка действия: выполняет операцию, обновляет окно и пытается сохранить результат.
void MainWindow::change(const std::function<void()>& operation)
{
    if (!ready) return;
    try {
        // Сначала меняем модель. Исключения бизнес-логики перехватываются и показываются в окне.
        operation();
        dirty = true;
        refreshAll();
        saveCurrent();
    }
    catch (const std::exception& error) { reportError(QString::fromUtf8(error.what())); }
}

// Перестраивает списки и каталог из модели, сохраняя выбранные идентификаторы.
void MainWindow::refreshAll()
{
    tabs->setEnabled(ready);
    retryButton->setVisible(!ready);
    saveButton->setEnabled(ready && dirty);
    databaseStatus->setText((!ready ? QStringLiteral("База недоступна · ") : dirty ? QStringLiteral("НЕ СОХРАНЕНО · ")
                                                                                : QStringLiteral("Сохранено · ")) + databasePath);
    setWindowModified(dirty);
    const auto previousItem = itemSelector->currentData();
    {
        // При программном заполнении блокируем сигналы, чтобы обработчики не срабатывали на промежуточных данных.
        const QSignalBlocker block(itemSelector);
        itemSelector->clear();
        for (const auto* item : cafe.getMenu().getItems()) {
            itemSelector->addItem(QString::fromStdString(item->getName()) + QStringLiteral(" — ") + money(item->getPriceKopecks())
                                 + (item->isAvailable() ? QString() : QStringLiteral(" (нет в наличии)")),
                                 QVariant::fromValue<qulonglong>(item->getId()));
        }
        const int index = itemSelector->findData(previousItem);
        if (index >= 0) itemSelector->setCurrentIndex(index);
    }
    {
        // Пересоздаём список по данным модели; выделение восстанавливаем по ID заказа.
        const QSignalBlocker block(orderList);
        orderList->clear();
        for (const auto& order : cafe.getOrders()) {
            auto* item = new QListWidgetItem(QStringLiteral("№%1 · столик %2\n%3%4").arg(static_cast<qulonglong>(order.getId()))
                .arg(order.getTableNumber()).arg(statusName(order.getStatus()), order.isPaid() ? QStringLiteral(" · оплачен") : QString()), orderList);
            item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(order.getId()));
            if (order.getId() == selectedOrderId) orderList->setCurrentItem(item);
        }
    }
    {
        // Таблица отображает модель, а ID в UserRole связывает строку с конкретным объектом.
        const QSignalBlocker block(menuTable);
        menuTable->setRowCount(0);
        for (const auto* item : cafe.getMenu().getItems()) {
            const int row = menuTable->rowCount();
            menuTable->insertRow(row);
            cell(menuTable, row, 0, QString::number(static_cast<qulonglong>(item->getId())));
            menuTable->item(row, 0)->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(item->getId()));
            cell(menuTable, row, 1, QString::fromStdString(item->getName()));
            cell(menuTable, row, 2, item->getKind() == MenuItemKind::Dish ? QStringLiteral("Блюдо") : QStringLiteral("Напиток"));
            cell(menuTable, row, 3, money(item->getPriceKopecks()));
            cell(menuTable, row, 4, QString::fromStdString(item->getPortionDescription()));
            cell(menuTable, row, 5, item->isAvailable() ? QStringLiteral("В наличии") : QStringLiteral("Нет в наличии"));
            if (item->getId() == selectedMenuId) menuTable->selectRow(row);
        }
    }
    if (selectedMenuId != 0) editMenuItem();
    showMenuItem();
    refreshOrder();
}

// Показывает строки выбранного заказа, суммы и доступные для его статуса действия.
void MainWindow::refreshOrder()
{
    const auto* order = cafe.findOrder(selectedOrderId);
    const bool editable = order && order->getStatus() == OrderStatus::Created;
    // Обновление таблицы не должно запускать обработчик смены выделения в середине перестроения.
    const QSignalBlocker blockLines(orderLines);
    orderLines->setRowCount(0);
    orderDetails->setText(QStringLiteral("Создайте заказ или выберите существующий слева."));
    totals->clear();
    const QSignalBlocker blockDiscount(discountType);
    discountType->setCurrentIndex(0);
    discountValue->clear();
    if (order) {
        orderDetails->setText(QStringLiteral("Заказ №%1 · столик %2 · %3 · %4\nСоздан: %5")
            .arg(static_cast<qulonglong>(order->getId())).arg(order->getTableNumber()).arg(statusName(order->getStatus()),
                 order->isPaid() ? QStringLiteral("оплачен") : QStringLiteral("не оплачен"),
                 QDateTime::fromSecsSinceEpoch(order->getCreatedAtUnixSeconds()).toString(QStringLiteral("dd.MM.yyyy HH:mm"))));
        for (const auto& line : order->getItems()) {
            const int row = orderLines->rowCount();
            orderLines->insertRow(row);
            cell(orderLines, row, 0, QString::fromStdString(line.getName()));
            cell(orderLines, row, 1, QString::fromStdString(line.getPortionDescription()));
            cell(orderLines, row, 2, money(line.getUnitPriceKopecks()));
            cell(orderLines, row, 3, QString::number(line.getQuantity()));
            cell(orderLines, row, 4, money(line.getSubtotalKopecks()));
        }
        if (const auto* discount = order->getDiscount()) {
            const bool percentage = discount->getKind() == DiscountKind::Percentage;
            discountType->setCurrentIndex(percentage ? 1 : 2);
            discountValue->setText(percentage ? QString::number(static_cast<qlonglong>(discount->getValue())) : moneyInput(discount->getValue()));
        }
        totals->setText(QStringLiteral("Сумма: %1    Скидка: %2    К оплате: %3")
            .arg(money(order->getSubtotalKopecks()), money(order->getDiscountKopecks()), money(order->getTotalKopecks())));
    }
    // Доступность кнопок отражает состояние заказа; проверки в ядре действуют независимо от интерфейса.
    itemSelector->setEnabled(editable);
    addQuantity->setEnabled(editable);
    const auto* item = cafe.findMenuItem(itemSelector->currentData().toULongLong());
    addItemButton->setEnabled(editable && item && item->isAvailable());
    lineQuantity->setEnabled(false);
    changeQuantityButton->setEnabled(false);
    removeLineButton->setEnabled(false);
    discountType->setEnabled(editable);
    discountValue->setEnabled(editable && discountType->currentIndex() != 0);
    applyDiscountButton->setEnabled(editable);
    prepareButton->setEnabled(editable && !order->getItems().empty());
    cancelButton->setEnabled(editable);
    readyButton->setEnabled(order && order->getStatus() == OrderStatus::Preparing);
    serveButton->setEnabled(order && order->getStatus() == OrderStatus::Ready);
    payButton->setEnabled(order && order->getStatus() == OrderStatus::Served && !order->isPaid());
    receiptButton->setEnabled(order && order->getStatus() == OrderStatus::Served && order->isPaid());
}

// Показывает порцию и доступность позиции, выбранной для добавления в заказ.
void MainWindow::showMenuItem()
{
    const auto* item = cafe.findMenuItem(itemSelector->currentData().toULongLong());
    itemDetails->setText(item ? QString::fromStdString(item->getPortionDescription()) + QStringLiteral(" · ")
                               + (item->isAvailable() ? QStringLiteral("В наличии") : QStringLiteral("Нет в наличии"))
                             : QStringLiteral("Меню пусто — добавьте позиции на вкладке «Меню»."));
    const auto* order = cafe.findOrder(selectedOrderId);
    addItemButton->setEnabled(order && order->getStatus() == OrderStatus::Created && item && item->isAvailable());
}

// Сбрасывает форму в режим создания новой позиции.
void MainWindow::resetMenuEditor()
{
    selectedMenuId = 0;
    const QSignalBlocker block(menuTable);
    menuTable->clearSelection();
    menuTable->setCurrentCell(-1, -1);
    menuType->setEnabled(true);
    menuType->setCurrentIndex(0);
    menuName->clear();
    menuPrice->setText(QStringLiteral("0,00"));
    menuPortion->setValue(250);
    menuAvailable->setChecked(true);
    menuHot->setChecked(false);
    menuHot->setEnabled(false);
    saveMenuButton->setText(QStringLiteral("Добавить в меню"));
    removeMenuButton->setEnabled(false);
}

// Переносит выбранную позицию меню в форму редактирования.
void MainWindow::editMenuItem()
{
    const int row = menuTable->currentRow();
    if (row < 0 || !menuTable->item(row, 0)) return;
    selectedMenuId = menuTable->item(row, 0)->data(Qt::UserRole).toULongLong();
    const auto* item = cafe.findMenuItem(selectedMenuId);
    if (!item) return;
    const auto* dish = dynamic_cast<const Dish*>(item);
    const auto* drink = dynamic_cast<const Drink*>(item);
    menuType->setCurrentIndex(dish ? 0 : 1);
    // При редактировании тип объекта сохраняется: существующее блюдо не превращается в напиток.
    menuType->setEnabled(false);
    menuName->setText(QString::fromStdString(item->getName()));
    menuPrice->setText(moneyInput(item->getPriceKopecks()));
    menuAvailable->setChecked(item->isAvailable());
    menuPortion->setValue(dish ? dish->getWeightGrams() : drink->getVolumeMl());
    menuHot->setChecked(drink && drink->isHot());
    saveMenuButton->setText(QStringLiteral("Сохранить позицию"));
    removeMenuButton->setEnabled(true);
}

// Читает поля формы, проверяет значения и создаёт либо изменяет позицию каталога.
void MainWindow::saveMenuItem()
{
    change([this] {
        const auto name = menuName->text().trimmed().toStdString();
        const auto price = parseMoney(menuPrice->text());
        const auto portion = menuPortion->value();
        const auto available = menuAvailable->isChecked();
        const auto hot = menuHot->isChecked();
        // Сначала проверяем весь набор, затем изменяем существующий объект.
        if (menuType->currentIndex() == 0) {
            Dish validated(1, name, price, available, portion);
            if (selectedMenuId == 0) selectedMenuId = cafe.createDish(name, price, available, portion);
            else {
                auto* item = dynamic_cast<Dish*>(cafe.findMenuItem(selectedMenuId));
                if (!item) throw std::logic_error("Блюдо не найдено");
                item->rename(validated.getName()); item->setPriceKopecks(price);
                item->setAvailable(available); item->setWeightGrams(portion);
            }
        }
        else {
            Drink validated(1, name, price, available, portion, hot);
            if (selectedMenuId == 0) selectedMenuId = cafe.createDrink(name, price, available, portion, hot);
            else {
                auto* item = dynamic_cast<Drink*>(cafe.findMenuItem(selectedMenuId));
                if (!item) throw std::logic_error("Напиток не найден");
                item->rename(validated.getName()); item->setPriceKopecks(price);
                item->setAvailable(available); item->setVolumeMl(portion); item->setHot(hot);
            }
        }
    });
}

// Возвращает выбранный заказ по ID или бросает исключение, если выбор отсутствует.
Order& MainWindow::currentOrder()
{
    auto* order = cafe.findOrder(selectedOrderId);
    if (!order) throw std::logic_error("Выберите заказ");
    return *order;
}
// Переводит выбранную строку таблицы в индекс заказа; отсутствие выбора является ошибкой.
std::size_t MainWindow::selectedLine() const
{
    const int row = orderLines->currentRow();
    if (row < 0) throw std::logic_error("Выберите строку заказа");
    return static_cast<std::size_t>(row);
}

// Открывает снимок чека в отдельном окне и подключает сохранение текста в UTF-8.
void MainWindow::showReceipt()
{
    try {
        const auto text = QString::fromStdString(cafe.createReceipt(selectedOrderId).toText());
        auto* dialog = new QDialog(this);
        dialog->setObjectName(QStringLiteral("receiptDialog"));
        // Окно чека удалится после закрытия; дочерние виджеты будут освобождены Qt.
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(QStringLiteral("Чек заказа №%1").arg(static_cast<qulonglong>(selectedOrderId)));
        dialog->resize(580, 600);
        auto* layout = new QVBoxLayout(dialog);
        auto* view = new QTextEdit(dialog);
        view->setObjectName(QStringLiteral("receiptText"));
        view->setReadOnly(true);
        view->setPlainText(text);
        layout->addWidget(view);
        auto* actions = new QHBoxLayout;
        auto* save = button(QStringLiteral("Сохранить TXT…"), "saveReceiptButton", dialog);
        auto* close = button(QStringLiteral("Закрыть"), "closeReceiptButton", dialog);
        actions->addWidget(save);
        actions->addStretch();
        actions->addWidget(close);
        layout->addLayout(actions);
        connect(close, &QPushButton::clicked, dialog, &QDialog::close);
        // Текст и ID захватываются по значению: открытый чек сохраняет свой снимок при выборе другого заказа.
        connect(save, &QPushButton::clicked, dialog, [dialog, text, id = selectedOrderId] {
            const auto path = QFileDialog::getSaveFileName(dialog, QStringLiteral("Сохранить чек"),
                QStringLiteral("receipt-%1.txt").arg(static_cast<qulonglong>(id)), QStringLiteral("Текст UTF-8 (*.txt)"));
            if (path.isEmpty()) return;
            // QSaveFile сначала пишет временный файл и заменяет целевой только при успешном commit().
            QSaveFile file(path);
            const auto bytes = text.toUtf8();
            if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
                QMessageBox::warning(dialog, QStringLiteral("Чек не сохранён"), file.errorString());
        });
        dialog->show();
    }
    catch (const std::exception& error) { reportError(QString::fromUtf8(error.what())); }
}

// Показывает сообщение об ошибке в общей строке окна.
void MainWindow::reportError(const QString& message) { errorLabel->setText(message); }

// Обрабатывает выход при несохранённых изменениях: сохранить, выйти без записи или остаться.
void MainWindow::closeEvent(QCloseEvent* event)
{
    // Вопрос о сохранении нужен только при изменениях, которые остались в памяти.
    if (!dirty) { event->accept(); return; }
    QMessageBox question(QMessageBox::Warning, QStringLiteral("Есть несохранённые изменения"),
                         QStringLiteral("Сохранить изменения перед выходом?"), QMessageBox::NoButton, this);
    auto* save = question.addButton(QStringLiteral("Сохранить"), QMessageBox::AcceptRole);
    auto* discard = question.addButton(QStringLiteral("Выйти без сохранения"), QMessageBox::DestructiveRole);
    question.addButton(QStringLiteral("Остаться"), QMessageBox::RejectRole);
    question.exec();
    if (question.clickedButton() == discard || (question.clickedButton() == save && saveCurrent())) event->accept();
    else event->ignore();
}
