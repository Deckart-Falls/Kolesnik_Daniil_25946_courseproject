/**
 * @file
 * @brief Реализация класса Order. Заказ: строки, скидка, стадия приготовления и отдельный признак оплаты.
 */

#include "order.h"

#include <chrono>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

// Обе суммы неотрицательны: это гарантирует OrderItem.
// Складывает две допустимые суммы, предварительно проверяя предел int64_t.
std::int64_t checkedSum(std::int64_t left, std::int64_t right)
{
    if (right > std::numeric_limits<std::int64_t>::max() - left) {
        throw std::overflow_error("Сумма заказа слишком велика");
    }
    return left + right;
}

// Одного ID недостаточно: изменённые цена, название или порция образуют другой снимок.
bool sameSnapshot(const OrderItem& left, const OrderItem& right)
{
    if (left.getMenuItemId() != right.getMenuItemId()) return false;
    if (left.getName() != right.getName()) return false;
    if (left.getPortionDescription() != right.getPortionDescription()) return false;
    return left.getUnitPriceKopecks() == right.getUnitPriceKopecks();
}

// Объединяет совпадающие снимки; при загрузке сохраняет отдельные строки, если их количество не складывается в int.
void appendOrMerge(std::vector<OrderItem>& lines, OrderItem candidate, bool restoring = false)
{
    for (auto& line : lines) {
        if (!sameSnapshot(line, candidate)) continue;
        if (candidate.getQuantity() > std::numeric_limits<int>::max() - line.getQuantity()) {
            // Старый корректный заказ может содержать больше INT_MAX единиц
            // в нескольких строках: сохраняем его читаемым без потери данных.
            if (restoring) continue;
            throw std::overflow_error("Количество позиции слишком велико");
        }
        line.setQuantity(line.getQuantity() + candidate.getQuantity());
        return;
    }
    lines.push_back(std::move(candidate));
}

// Заказ проверяет результат любой стратегии: скидка должна лежать между нулём и суммой заказа.
std::int64_t calculateDiscount(const Discount* strategy, std::int64_t subtotalKopecks)
{
    if (strategy == nullptr) {
        return 0;
    }

    const auto amount = strategy->calculateKopecks(subtotalKopecks);
    if (amount < 0 || amount > subtotalKopecks) {
        throw std::logic_error("Стратегия вернула недопустимый размер скидки");
    }
    return amount;
}

} // анонимное пространство имён

// Создаёт пустой заказ для положительного номера стола и запоминает текущее время.
Order::Order(std::uint64_t orderId, int orderTableNumber)
    : id(orderId),
      tableNumber(orderTableNumber),
      createdAtUnixSeconds(std::chrono::duration_cast<std::chrono::seconds>(
          std::chrono::system_clock::now().time_since_epoch()).count())
{
    if (id == 0) {
        throw std::invalid_argument("ID заказа должен быть больше нуля");
    }
    if (tableNumber <= 0) {
        throw std::invalid_argument("Номер столика должен быть больше нуля");
    }
}

// Восстанавливает сохранённый заказ, проверяет состояние и объединяет совместимые строки.
Order Order::restore(std::uint64_t id, int tableNumber, std::int64_t createdAtUnixSeconds,
                      std::vector<OrderItem> items, OrderStatus restoredStatus, bool restoredPaid,
                      std::unique_ptr<Discount> restoredDiscount)
{
    Order order(id, tableNumber);
    if (createdAtUnixSeconds < 0) throw std::invalid_argument("Время заказа не может быть отрицательным");
    switch (restoredStatus) {
    case OrderStatus::Created:
    case OrderStatus::Cancelled: break;
    case OrderStatus::Preparing:
    case OrderStatus::Ready:
    case OrderStatus::Served:
        if (items.empty()) throw std::invalid_argument("Заказ в работе не может быть пустым");
        break;
    default: throw std::invalid_argument("Неизвестный статус заказа");
    }
    if (restoredPaid && restoredStatus != OrderStatus::Served) {
        throw std::invalid_argument("Оплаченным может быть только выданный заказ");
    }
    order.createdAtUnixSeconds = createdAtUnixSeconds;
    // В старых базах одинаковые позиции могли сохраняться разными строками.
    for (auto& line : items) appendOrMerge(order.items, std::move(line), true);
    order.setDiscount(std::move(restoredDiscount)); // Также проверяет общую сумму.
    order.status = restoredStatus;
    order.paid = restoredPaid;
    return order;
}

// Возвращает постоянный номер заказа.
std::uint64_t Order::getId() const
{
    return id;
}

// Возвращает номер обслуживаемого стола.
int Order::getTableNumber() const
{
    return tableNumber;
}

// Возвращает время создания в секундах от начала эпохи Unix.
std::int64_t Order::getCreatedAtUnixSeconds() const
{
    return createdAtUnixSeconds;
}

// Возвращает стадию приготовления и выдачи.
OrderStatus Order::getStatus() const
{
    return status;
}

// Возвращает признак оплаты, который хранится отдельно от статуса.
bool Order::isPaid() const
{
    return paid;
}

// Даёт доступ к строкам только для чтения; менять их следует методами заказа.
const std::vector<OrderItem>& Order::getItems() const
{
    return items;
}

// Суммирует стоимость всех строк с проверкой переполнения.
std::int64_t Order::getSubtotalKopecks() const
{
    std::int64_t total = 0;
    for (const auto& item : items) {
        total = checkedSum(total, item.getSubtotalKopecks());
    }
    return total;
}

// Возвращает невладеющий указатель на стратегию или nullptr; замена скидки его инвалидирует.
const Discount* Order::getDiscount() const
{
    return discount.get();
}

// Рассчитывает размер скидки для текущего состава заказа.
std::int64_t Order::getDiscountKopecks() const
{
    return calculateDiscount(discount.get(), getSubtotalKopecks());
}

// Вычисляет сумму к оплате: стоимость строк минус допустимая скидка.
std::int64_t Order::getTotalKopecks() const
{
    const auto subtotal = getSubtotalKopecks();
    return subtotal - calculateDiscount(discount.get(), subtotal);
}

// Принимает владение новой стратегией; ошибочная стратегия не заменяет прежнюю.
void Order::setDiscount(std::unique_ptr<Discount> newDiscount)
{
    ensureEditable();
    // Проверяем новую стратегию до замены, сохраняя прежнюю при ошибке.
    calculateDiscount(newDiscount.get(), getSubtotalKopecks());
    discount = std::move(newDiscount);
}

// Освобождает стратегию и снимает скидку с редактируемого заказа.
void Order::clearDiscount()
{
    ensureEditable();
    discount.reset();
}

// Добавляет доступную позицию или увеличивает количество совпадающего снимка.
void Order::addItem(const MenuItem& item, int quantity)
{
    ensureEditable();
    if (!item.isAvailable()) {
        throw std::invalid_argument("Позиция меню недоступна для заказа");
    }

    OrderItem newLine(item, quantity);
    checkedSum(getSubtotalKopecks(), newLine.getSubtotalKopecks());
    // Меняем заказ только после всех проверок.
    appendOrMerge(items, std::move(newLine));
}

// Меняет количество строки по индексу с нуля после проверки новой общей суммы.
void Order::changeQuantity(std::size_t lineIndex, int newQuantity)
{
    ensureEditable();
    auto& line = items.at(lineIndex); // Неверный индекс: std::out_of_range.
    // Проверяем изменение на копии, чтобы исключение не оставило заказ частично изменённым.
    auto candidate = line;
    candidate.setQuantity(newQuantity);

    const auto otherLinesTotal = getSubtotalKopecks() - line.getSubtotalKopecks();
    checkedSum(otherLinesTotal, candidate.getSubtotalKopecks());
    line.setQuantity(newQuantity);
}

// Удаляет строку по текущему индексу; оставшиеся строки сдвигаются.
void Order::removeItem(std::size_t lineIndex)
{
    ensureEditable();
    if (lineIndex >= items.size()) {
        throw std::out_of_range("Строка заказа не найдена");
    }
    items.erase(items.begin() + static_cast<std::vector<OrderItem>::difference_type>(lineIndex));
}

// Общий защитный метод: проверяет ожидаемую стадию перед операцией.
void Order::requireStatus(OrderStatus expected, const char* message) const
{
    if (status != expected) {
        throw std::logic_error(message);
    }
}

// Проверяет, что состав и скидку ещё разрешено изменять.
void Order::ensureEditable() const
{
    requireStatus(OrderStatus::Created,
                  "Состав и скидку можно менять только у нового заказа");
}

// Переводит непустой новый заказ в приготовление и блокирует редактирование.
void Order::startPreparing()
{
    requireStatus(OrderStatus::Created, "Приготовление можно начать только для нового заказа");
    if (items.empty()) {
        throw std::logic_error("Нельзя начать приготовление пустого заказа");
    }
    // Проверяем расчёты до смены состояния.
    getTotalKopecks();
    status = OrderStatus::Preparing;
}

// Разрешает переход только из Preparing в Ready.
void Order::markReady()
{
    requireStatus(OrderStatus::Preparing, "Готовность можно отметить только после начала приготовления");
    status = OrderStatus::Ready;
}

// Разрешает переход только из Ready в Served.
void Order::markServed()
{
    requireStatus(OrderStatus::Ready, "Выдать можно только готовый заказ");
    status = OrderStatus::Served;
}

// Отменяет только новый заказ, сохраняя его строки для истории.
void Order::cancel()
{
    requireStatus(OrderStatus::Created, "Отменить можно только новый заказ");
    status = OrderStatus::Cancelled;
}

// Отмечает оплату выданного заказа; повторная оплата вызывает исключение.
void Order::markPaid()
{
    requireStatus(OrderStatus::Served, "Оплатить можно только выданный заказ");
    if (paid) {
        throw std::logic_error("Заказ уже оплачен");
    }
    paid = true;
}
