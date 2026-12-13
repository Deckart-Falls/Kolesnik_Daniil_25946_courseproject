/**
 * @file
 * @brief Реализация класса CafeService. Модель кафе в памяти: владеет меню, заказами и счётчиками ID.
 */

#include "cafeservice.h"

#include "dish.h"
#include "drink.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace {

// Положительные ID должны помещаться в SQLite INTEGER.
constexpr auto maximumId = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

// Отдельно проверяет исчерпание диапазона до создания нового объекта.
void requireAvailableId(std::uint64_t nextId)
{
    if (nextId > maximumId) throw std::overflow_error("Диапазон идентификаторов исчерпан");
}

// Проверяет совместимость загружаемых ID с положительным SQLite INTEGER.
void validateId(std::uint64_t id)
{
    if (id == 0 || id > maximumId) throw std::invalid_argument("ID не помещается в положительный SQLite INTEGER");
}

// Проверяет связи статуса, оплаты, состава и итоговой суммы при импорте модели.
void validateOrder(const Order& order)
{
    validateId(order.getId());
    if (order.isPaid() && order.getStatus() != OrderStatus::Served) {
        throw std::invalid_argument("Оплаченным может быть только выданный заказ");
    }
    switch (order.getStatus()) {
    case OrderStatus::Created:
    case OrderStatus::Cancelled:
        break;
    case OrderStatus::Preparing:
    case OrderStatus::Ready:
    case OrderStatus::Served:
        if (order.getItems().empty()) throw std::invalid_argument("Заказ в работе не может быть пустым");
        break;
    default:
        throw std::invalid_argument("Неизвестный статус заказа");
    }
    for (const auto& line : order.getItems()) validateId(line.getMenuItemId());
    order.getTotalKopecks();
}

} // анонимное пространство имён

// Возвращает каталог только для чтения.
const Menu& CafeService::getMenu() const { return menu; }
// Возвращает историю заказов только для чтения.
const std::vector<Order>& CafeService::getOrders() const { return orders; }
// Возвращает следующий ID меню, включая историю уже удалённых позиций.
std::uint64_t CafeService::getNextMenuItemId() const { return nextMenuItemId; }
// Возвращает следующий ID заказа.
std::uint64_t CafeService::getNextOrderId() const { return nextOrderId; }
// Ищет позицию каталога; возвращает невладеющий указатель либо nullptr.
MenuItem* CafeService::findMenuItem(std::uint64_t id) { return menu.findById(id); }
// Ищет позицию каталога; возвращает невладеющий указатель либо nullptr.
const MenuItem* CafeService::findMenuItem(std::uint64_t id) const { return menu.findById(id); }

// Ищет заказ; указатель может инвалидироваться при добавлении заказов или замене модели.
Order* CafeService::findOrder(std::uint64_t id)
{
    const auto found = std::find_if(orders.begin(), orders.end(),
                                  [id](const Order& order) { return order.getId() == id; });
    return found == orders.end() ? nullptr : &*found;
}

// Ищет заказ; указатель может инвалидироваться при добавлении заказов или замене модели.
const Order* CafeService::findOrder(std::uint64_t id) const
{
    const auto found = std::find_if(orders.begin(), orders.end(),
                                  [id](const Order& order) { return order.getId() == id; });
    return found == orders.end() ? nullptr : &*found;
}

// Создаёт блюдо и выдаёт новый ID только после успешного добавления.
std::uint64_t CafeService::createDish(std::string name, std::int64_t priceKopecks,
                                       bool available, int weightGrams)
{
    requireAvailableId(nextMenuItemId);
    menu.addItem(std::make_unique<Dish>(nextMenuItemId, std::move(name), priceKopecks, available, weightGrams));
    return nextMenuItemId++;
}

// Создаёт напиток и выдаёт новый ID только после успешного добавления.
std::uint64_t CafeService::createDrink(std::string name, std::int64_t priceKopecks,
                                        bool available, int volumeMl, bool hot)
{
    requireAvailableId(nextMenuItemId);
    menu.addItem(std::make_unique<Drink>(nextMenuItemId, std::move(name), priceKopecks, available, volumeMl, hot));
    return nextMenuItemId++;
}

// Создаёт заказ для стола и возвращает его ID.
std::uint64_t CafeService::createOrder(int tableNumber)
{
    requireAvailableId(nextOrderId);
    orders.emplace_back(nextOrderId, tableNumber);
    return nextOrderId++;
}

// Удаляет позицию из каталога; снимки в старых заказах сохраняются.
void CafeService::removeMenuItem(std::uint64_t id)
{
    if (!menu.removeItem(id)) throw std::out_of_range("Позиция меню не найдена");
}

// Связывает ID заказа и позиции с объектами и делегирует добавление классу Order.
void CafeService::addItemToOrder(std::uint64_t orderId, std::uint64_t menuItemId, int quantity)
{
    auto* order = findOrder(orderId);
    const auto* item = findMenuItem(menuItemId);
    if (order == nullptr) throw std::out_of_range("Заказ не найден");
    if (item == nullptr) throw std::out_of_range("Позиция меню не найдена");
    order->addItem(*item, quantity);
}

// Находит заказ и создаёт независимый снимок чека.
Receipt CafeService::createReceipt(std::uint64_t orderId) const
{
    const auto* order = findOrder(orderId);
    if (order == nullptr) throw std::out_of_range("Заказ не найден");
    return Receipt(*order);
}

// Проверяет загруженную модель и счётчики целиком, затем принимает владение контейнерами.
void CafeService::replaceData(Menu newMenu, std::vector<Order> newOrders,
                              std::uint64_t savedNextMenuItemId, std::uint64_t savedNextOrderId)
{
    std::uint64_t menuNext = 1;
    for (const auto* item : newMenu.getItems()) {
        validateId(item->getId());
        menuNext = std::max(menuNext, item->getId() + 1);
    }
    std::uint64_t orderNext = 1;
    // Множество позволяет обнаружить повторные ID заказов до замены текущих данных.
    std::unordered_set<std::uint64_t> seen;
    for (const auto& order : newOrders) {
        validateOrder(order);
        if (!seen.insert(order.getId()).second) throw std::invalid_argument("Повторный ID заказа");
        orderNext = std::max(orderNext, order.getId() + 1);
        // ID удалённых позиций сохраняются в истории и тоже не должны выдаваться заново.
        for (const auto& line : order.getItems()) {
            menuNext = std::max(menuNext, line.getMenuItemId() + 1);
        }
    }
    // Сохранённый счётчик может быть больше вычисленного: ранее выданные ID не переиспользуем.
    const auto useSavedCounter = [](std::uint64_t computed, std::uint64_t saved) {
        if (saved == 0) return computed;
        if (saved < computed || saved > maximumId + 1) throw std::invalid_argument("Некорректный счётчик ID");
        return saved;
    };
    menuNext = useSavedCounter(menuNext, savedNextMenuItemId);
    orderNext = useSavedCounter(orderNext, savedNextOrderId);
    // Перемещение этих контейнеров не бросает исключений; частичной замены нет.
    menu = std::move(newMenu);
    orders = std::move(newOrders);
    nextMenuItemId = menuNext;
    nextOrderId = orderNext;
}
