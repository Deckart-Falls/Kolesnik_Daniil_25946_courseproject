/**
 * \file
 * \brief Модель кафе в памяти: владеет меню, заказами и счётчиками ID.
 *
 * \details Не зависит от Qt; окно и хранилище обращаются к этой модели.
 */

#pragma once

#include "menu.h"
#include "order.h"
#include "receipt.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * \brief Модель кафе в памяти: владеет меню, заказами и счётчиками ID.
 *
 * \details Связывает каталог и историю заказов и выдаёт новые идентификаторы. При загрузке учитывает ID удалённых позиций, сохранившихся в истории. Не зависит от Qt.
 * \version 0.1.0
 *
 * \warning Указатель на заказ может стать недействительным после добавления заказа в vector или замены модели. Для длительного выбора храните ID.
 */
class CafeService
{
public:
    /**
     * \brief Возвращает каталог только для чтения.
     * \return Ссылка на каталог только для чтения.
     */
    const Menu& getMenu() const;
    /**
     * \brief Возвращает историю заказов только для чтения.
     * \return Ссылка на историю заказов только для чтения.
     */
    const std::vector<Order>& getOrders() const;
    /**
     * \brief Возвращает следующий ID меню, включая историю уже удалённых позиций.
     * \return Следующий ID позиции меню.
     */
    std::uint64_t getNextMenuItemId() const;
    /**
     * \brief Возвращает следующий ID заказа.
     * \return Следующий ID заказа.
     */
    std::uint64_t getNextOrderId() const;
    /**
     * \brief Ищет позицию каталога; возвращает невладеющий указатель либо nullptr.
     * \param[in] id Идентификатор искомого объекта.
     * \return Невладеющий указатель на найденный объект либо nullptr.
     */
    MenuItem* findMenuItem(std::uint64_t id);
    /**
     * \brief Ищет позицию каталога; возвращает невладеющий указатель либо nullptr.
     * \param[in] id Идентификатор искомого объекта.
     * \return Невладеющий указатель на найденный объект либо nullptr. Доступ только для чтения.
     */
    const MenuItem* findMenuItem(std::uint64_t id) const;
    /**
     * \brief Ищет заказ; указатель может инвалидироваться при добавлении заказов или замене модели.
     * \param[in] id Идентификатор искомого объекта.
     * \return Невладеющий указатель на найденный объект либо nullptr.
     */
    Order* findOrder(std::uint64_t id);
    /**
     * \brief Ищет заказ; указатель может инвалидироваться при добавлении заказов или замене модели.
     * \param[in] id Идентификатор искомого объекта.
     * \return Невладеющий указатель на найденный объект либо nullptr. Доступ только для чтения.
     */
    const Order* findOrder(std::uint64_t id) const;

    /**
     * \brief Создаёт блюдо и выдаёт новый ID только после успешного добавления.
     * \param[in] name Название позиции, содержащее хотя бы один непробельный символ.
     * \param[in] priceKopecks Неотрицательная цена одной порции в целых копейках.
     * \param[in] available true, если позицию разрешено добавлять в заказ.
     * \param[in] weightGrams Положительная масса одной порции в граммах.
     * \return ID успешно добавленного блюда.
     * \throw std::invalid_argument Параметры создаваемого объекта не прошли проверки его класса.
     * \throw std::overflow_error Диапазон идентификаторов SQLite INTEGER исчерпан.
     */
    std::uint64_t createDish(std::string name, std::int64_t priceKopecks,
                             bool available, int weightGrams);
    /**
     * \brief Создаёт напиток и выдаёт новый ID только после успешного добавления.
     * \param[in] name Название позиции, содержащее хотя бы один непробельный символ.
     * \param[in] priceKopecks Неотрицательная цена одной порции в целых копейках.
     * \param[in] available true, если позицию разрешено добавлять в заказ.
     * \param[in] volumeMl Положительный объём одной порции в миллилитрах.
     * \param[in] hot true для горячей подачи и false для холодной.
     * \return ID успешно добавленного напитка.
     * \throw std::invalid_argument Параметры создаваемого объекта не прошли проверки его класса.
     * \throw std::overflow_error Диапазон идентификаторов SQLite INTEGER исчерпан.
     */
    std::uint64_t createDrink(std::string name, std::int64_t priceKopecks,
                              bool available, int volumeMl, bool hot);
    /**
     * \brief Создаёт заказ для стола и возвращает его ID.
     * \param[in] tableNumber Положительный номер обслуживаемого стола.
     * \return ID успешно созданного заказа.
     * \throw std::invalid_argument Параметры создаваемого объекта не прошли проверки его класса.
     * \throw std::overflow_error Диапазон идентификаторов SQLite INTEGER исчерпан.
     */
    std::uint64_t createOrder(int tableNumber);
    /**
     * \brief Удаляет позицию из каталога; снимки в старых заказах сохраняются.
     * \param[in] id Идентификатор искомого объекта.
     * \throw std::out_of_range Запрошенный заказ или позиция меню отсутствует.
     */
    void removeMenuItem(std::uint64_t id);
    /**
     * \brief Связывает ID заказа и позиции с объектами и делегирует добавление классу Order.
     * \param[in] orderId Идентификатор заказа, который требуется найти.
     * \param[in] menuItemId ID исходной позиции меню, сохранённый в строке заказа.
     * \param[in] quantity Положительное количество единиц позиции.
     * \throw std::out_of_range Запрошенный заказ или позиция меню отсутствует.
     * \throw std::invalid_argument Позиция недоступна либо количество неположительно.
     * \throw std::logic_error Состояние заказа не допускает добавление позиции или создание чека.
     * \throw std::overflow_error Стоимость или количество выходит за допустимый диапазон.
     */
    void addItemToOrder(std::uint64_t orderId, std::uint64_t menuItemId, int quantity);
    /**
     * \brief Находит заказ и создаёт независимый снимок чека.
     * \param[in] orderId Идентификатор заказа, который требуется найти.
     * \return Независимый снимок чека.
     * \throw std::out_of_range Запрошенный заказ или позиция меню отсутствует.
     * \throw std::logic_error Состояние заказа не допускает добавление позиции или создание чека.
     */
    Receipt createReceipt(std::uint64_t orderId) const;

    // Принимает владение проверяемыми данными. Прежняя модель заменяется только при успехе.
    /**
     * \brief Проверяет загруженную модель и счётчики целиком, затем принимает владение контейнерами.
     * \param[in] newMenu Новый каталог, владение которым передаётся при вызове.
     * \param[in] newOrders Новая история заказов, передаваемая по значению.
     * \param[in] savedNextMenuItemId Следующий ID меню из базы. Ноль означает вычисление по данным.
     * \param[in] savedNextOrderId Следующий ID заказа из базы. Ноль означает вычисление по данным.
     * \throw std::invalid_argument Нарушены уникальность ID, правила состояния или согласованность счётчиков.
     * \throw std::overflow_error Сумма загружаемого заказа выходит за допустимый диапазон.
     * \note При ошибке текущая модель остаётся прежней. Переданные по значению контейнеры не возвращаются вызывающему коду.
     */
    void replaceData(Menu newMenu, std::vector<Order> newOrders,
                     std::uint64_t savedNextMenuItemId = 0, std::uint64_t savedNextOrderId = 0);

private:
    Menu menu; ///< Каталог текущих позиций.
    std::vector<Order> orders; ///< Заказы, включая завершённые и отменённые.
    std::uint64_t nextMenuItemId = 1; ///< Следующий свободный ID меню; не уменьшается после удаления позиции.
    std::uint64_t nextOrderId = 1; ///< Следующий свободный ID заказа.
};
