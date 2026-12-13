/**
 * \file
 * \brief Объявление главного окна. Формы создаются в C++, без файла .ui.
 */

#pragma once

#include "../core/cafeservice.h"
#include "../storage/databasestorage.h"
#include <QMainWindow>
#include <functional>

// Предварительные объявления достаточны для полей-указателей и уменьшают зависимости заголовка.
class QCheckBox;
class QCloseEvent;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;

/**
 * \brief Главное окно управления меню и заказами кафе.
 *
 * \details Создаёт две вкладки средствами Qt Widgets без файла .ui. Передаёт операции классам ядра и хранилищу. После успешного изменения модели обновляет представление и пытается сохранить данные.
 * \version 0.1.0
 *
 * \note Дочерние виджеты принадлежат дереву QObject и освобождаются Qt. Ошибки операций выводятся в общей строке окна.
 */
class MainWindow final : public QMainWindow
{
public:
    /**
     * \brief Создаёт виджеты, соединяет сигналы с обработчиками и загружает модель из SQLite.
     * \param[in] parent Родительское окно Qt либо nullptr для самостоятельного окна.
     * \param[in] databasePath Путь к файлу базы данных, с которым будет работать окно.
     */
    explicit MainWindow(QWidget* parent = nullptr,
                        QString databasePath = QStringLiteral("runtime/cafe.db"));
protected:
    /**
     * \brief Обрабатывает выход при несохранённых изменениях: сохранить, выйти без записи или остаться.
     * \param[in,out] event Событие закрытия, принимаемое или отклоняемое в зависимости от выбора пользователя.
     */
    void closeEvent(QCloseEvent* event) override;
private:
    /**
     * \brief Строит вкладку заказов и подключает действия над составом, скидкой, статусами и оплатой.
     */
    void buildOrdersTab();
    /**
     * \brief Строит каталог и форму добавления/редактирования блюд и напитков.
     */
    void buildMenuTab();
    /**
     * \brief Открывает базу, загружает модель и заполняет демонстрационное меню только для нового файла.
     */
    void openStorage();
    /**
     * \brief Пытается сохранить модель; при ошибке оставляет dirty и возможность повтора.
     * \return true после успешной записи и false при недоступности базы или ошибке.
     */
    bool saveCurrent();
    /**
     * \brief Общая обёртка действия: выполняет операцию, обновляет окно и пытается сохранить результат.
     * \param[in] operation Операция над моделью. Исключения перехватываются и отображаются пользователю.
     */
    void change(const std::function<void()>& operation);
    /**
     * \brief Перестраивает списки и каталог из модели, сохраняя выбранные идентификаторы.
     */
    void refreshAll();
    /**
     * \brief Показывает строки выбранного заказа, суммы и доступные для его статуса действия.
     */
    void refreshOrder();
    /**
     * \brief Показывает порцию и доступность позиции, выбранной для добавления в заказ.
     */
    void showMenuItem();
    /**
     * \brief Сбрасывает форму в режим создания новой позиции.
     */
    void resetMenuEditor();
    /**
     * \brief Переносит выбранную позицию меню в форму редактирования.
     */
    void editMenuItem();
    /**
     * \brief Читает поля формы, проверяет значения и создаёт либо изменяет позицию каталога.
     */
    void saveMenuItem();
    /**
     * \brief Открывает снимок чека в отдельном окне и подключает сохранение текста в UTF-8.
     */
    void showReceipt();
    /**
     * \brief Показывает сообщение об ошибке в общей строке окна.
     * \param[in] message Текст исключения при несовпадении текущего и ожидаемого статусов.
     */
    void reportError(const QString& message);
    /**
     * \brief Возвращает выбранный заказ по ID или бросает исключение, если выбор отсутствует.
     * \return Ссылка на выбранный заказ в модели.
     * \throw std::logic_error Заказ или строка не выбраны.
     */
    Order& currentOrder();
    /**
     * \brief Переводит выбранную строку таблицы в индекс заказа; отсутствие выбора является ошибкой.
     * \return Индекс выбранной строки, начиная с нуля.
     * \throw std::logic_error Заказ или строка не выбраны.
     */
    std::size_t selectedLine() const;

    CafeService cafe; ///< Модель в оперативной памяти: меню, заказы и счётчики ID.
    DatabaseStorage storage; ///< Соединение с SQLite и операции сохранения/загрузки модели.
    QString databasePath; ///< Абсолютный путь базы для сообщения пользователю и определения нового файла.
    bool ready = false; ///< Данные успешно загружены и операции интерфейса разрешены.
    bool dirty = false; ///< В памяти есть изменения, которые ещё не удалось записать в SQLite.
    std::uint64_t selectedOrderId = 0; ///< ID выбранного заказа; 0 означает отсутствие выбора.
    std::uint64_t selectedMenuId = 0; ///< ID редактируемой позиции; 0 означает создание новой.

    // Путь базы и состояние сохранения.
    QLabel* databaseStatus; ///< Виджеты принадлежат родительским QObject: Qt удаляет их вместе с деревом окна.
    QLabel* errorLabel; ///< Последняя ошибка операции.
    QPushButton* saveButton; ///< Ручной повтор записи несохранённых изменений.
    QPushButton* retryButton; ///< Повтор открытия недоступной базы.
    QTabWidget* tabs; ///< Контейнер вкладок «Заказы» и «Меню».
    QListWidget* orderList; ///< Список заказов с ID в Qt::UserRole.
    QSpinBox* tableNumber; ///< Номер стола для нового заказа.
    QLabel* orderDetails; ///< Статус, оплата и время выбранного заказа.
    QComboBox* itemSelector; ///< Выбор позиции меню; ID хранится отдельно от отображаемого текста.
    QLabel* itemDetails; ///< Описание порции и доступности выбранной позиции.
    QSpinBox* addQuantity; ///< Количество добавляемых единиц.
    QPushButton* addItemButton; ///< Добавление позиции в текущий заказ.
    QTableWidget* orderLines; ///< Таблица снимков строк выбранного заказа.
    QSpinBox* lineQuantity; ///< Новое количество выбранной строки.
    QPushButton* changeQuantityButton; ///< Применение нового количества.
    QPushButton* removeLineButton; ///< Удаление выбранной строки заказа.
    QComboBox* discountType; ///< Выбор отсутствия, процентной или фиксированной скидки.
    QLineEdit* discountValue; ///< Введённый процент либо сумма скидки в рублях.
    QPushButton* applyDiscountButton; ///< Применение выбранной стратегии.
    QLabel* totals; ///< Сумма до скидки, размер скидки и итог к оплате.
    QPushButton* prepareButton; ///< Переход из Created в Preparing.
    QPushButton* readyButton; ///< Переход из Preparing в Ready.
    QPushButton* serveButton; ///< Переход из Ready в Served.
    QPushButton* payButton; ///< Отметка оплаты выданного заказа.
    QPushButton* cancelButton; ///< Отмена нового заказа.
    QPushButton* receiptButton; ///< Просмотр чека выданного и оплаченного заказа.
    QTableWidget* menuTable; ///< Таблица текущего каталога.
    QComboBox* menuType; ///< Тип создаваемой позиции: блюдо или напиток.
    QLineEdit* menuName; ///< Название в форме меню.
    QLineEdit* menuPrice; ///< Цена в рублях, которую parseMoney переводит в целые копейки.
    QSpinBox* menuPortion; ///< Масса в граммах либо объём в миллилитрах.
    QLabel* portionLabel; ///< Подпись единицы измерения порции.
    QCheckBox* menuAvailable; ///< Разрешение добавлять позицию в новые строки заказов.
    QCheckBox* menuHot; ///< Признак горячего напитка.
    QPushButton* saveMenuButton; ///< Добавление новой позиции либо сохранение выбранной.
    QPushButton* removeMenuButton; ///< Удаление выбранной позиции из каталога.
};
