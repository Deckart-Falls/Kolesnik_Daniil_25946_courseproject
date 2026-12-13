/**
 * @file
 * @brief Реализация класса Receipt. Неизменяемый извне снимок выданного и оплаченного заказа.
 */

#include "receipt.h"

#include <ctime>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace {

// Разбивает целые копейки на рубли и двузначный остаток без вычислений с double.
std::string formatMoney(std::int64_t kopecks)
{
    const auto remainder = kopecks % 100;
    return std::to_string(kopecks / 100) + ',' + (remainder < 10 ? "0" : "")
           + std::to_string(remainder) + " руб.";
}

// Создаёт подпись скидки и отклоняет неизвестное или некорректное описание стратегии.
std::string describeDiscount(const Discount* discount)
{
    if (discount == nullptr) return "Нет";
    const auto value = discount->getValue();
    switch (discount->getKind()) {
    case DiscountKind::Percentage:
        if (value >= 0 && value <= 100) return std::to_string(value) + "%";
        break;
    case DiscountKind::Fixed:
        if (value >= 0) return formatMoney(value);
        break;
    }
    throw std::logic_error("Некорректное описание скидки для чека");
}

} // анонимное пространство имён

// Копирует данные непустого выданного и оплаченного заказа; иначе бросает исключение.
Receipt::Receipt(const Order& order)
    : orderId(order.getId()),
      tableNumber(order.getTableNumber()),
      createdAtUnixSeconds(order.getCreatedAtUnixSeconds()),
      paid(order.isPaid())
{
    if (order.getStatus() != OrderStatus::Served || !paid || order.getItems().empty()) {
        throw std::logic_error("Чек можно сформировать только для выданного и оплаченного заказа");
    }
    items = order.getItems();
    subtotalKopecks = order.getSubtotalKopecks();
    discountKopecks = order.getDiscountKopecks();
    totalKopecks = subtotalKopecks - discountKopecks;
    discountDescription = describeDiscount(order.getDiscount());
}

// Возвращает номер исходного заказа.
std::uint64_t Receipt::getOrderId() const { return orderId; }
// Возвращает номер стола из снимка.
int Receipt::getTableNumber() const { return tableNumber; }
// Возвращает сохранённое время создания заказа.
std::int64_t Receipt::getCreatedAtUnixSeconds() const { return createdAtUnixSeconds; }
// Возвращает строки чека для чтения.
const std::vector<OrderItem>& Receipt::getItems() const { return items; }
// Возвращает сохранённую сумму до скидки.
std::int64_t Receipt::getSubtotalKopecks() const { return subtotalKopecks; }
// Возвращает текст вида скидки и её параметра.
const std::string& Receipt::getDiscountDescription() const { return discountDescription; }
// Возвращает фактически применённую скидку.
std::int64_t Receipt::getDiscountKopecks() const { return discountKopecks; }
// Возвращает итоговую сумму чека.
std::int64_t Receipt::getTotalKopecks() const { return totalKopecks; }
// Возвращает сохранённое подтверждение оплаты.
bool Receipt::isPaid() const { return paid; }

// Формирует готовый текст чека с суммами и временем в UTC; файл не создаёт.
std::string Receipt::toText() const
{
    const auto timestamp = static_cast<std::time_t>(createdAtUnixSeconds);
    // UTC делает текст воспроизводимым; gmtime возвращает nullptr для непредставимого времени.
    const auto* utcTime = std::gmtime(&timestamp);
    if (utcTime == nullptr) throw std::runtime_error("Не удалось представить время заказа");
    // Копируем результат gmtime: функция использует внутренний общий буфер.
    const auto time = *utcTime;
    std::ostringstream text;
    // Классическая локаль исключает зависимость формата чисел и даты от настроек компьютера.
    text.imbue(std::locale::classic());
    text << "ЧЕК\nЗаказ № " << orderId << "\nСтолик: " << tableNumber
         << "\nСоздан: " << std::put_time(&time, "%Y-%m-%d %H:%M:%S") << " UTC\n\n";
    for (std::size_t index = 0; index < items.size(); ++index) {
        const auto& line = items[index];
        text << index + 1 << ". " << line.getName() << " (" << line.getPortionDescription() << ")\n"
             << "   " << line.getQuantity() << " x " << formatMoney(line.getUnitPriceKopecks())
             << " = " << formatMoney(line.getSubtotalKopecks()) << '\n';
    }
    text << "\nСумма без скидки: " << formatMoney(subtotalKopecks)
         << "\nСкидка (" << discountDescription << "): " << formatMoney(discountKopecks)
         << "\nИтого: " << formatMoney(totalKopecks) << "\nОплата: оплачено\n";
    return text.str();
}
