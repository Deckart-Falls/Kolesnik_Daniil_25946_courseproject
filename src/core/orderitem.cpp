/**
 * @file
 * @brief Реализация класса OrderItem. Одна строка заказа со снимком данных позиции на момент добавления.
 */

#include "orderitem.h"

#include <limits>
#include <stdexcept>
#include <algorithm>
#include <cctype>
#include <utility>

// Создаёт и проверяет снимок позиции и количество.
OrderItem::OrderItem(const MenuItem& item, int itemQuantity)
    // Делегирующий конструктор собирает снимок и передаёт проверку общему конструктору.
    : OrderItem(item.getId(), item.getName(), item.getPortionDescription(),
                item.getPriceKopecks(), itemQuantity)
{
}

// Создаёт и проверяет снимок позиции и количество.
OrderItem::OrderItem(std::uint64_t sourceId, std::string itemName, std::string portion,
                     std::int64_t price, int itemQuantity)
    : menuItemId(sourceId), name(std::move(itemName)), portionDescription(std::move(portion)),
      unitPriceKopecks(price),
      quantity(0)
{
    // Текст из базы тоже проверяется: одного доверия к SQL-ограничениям недостаточно.
    const auto blank = [](const std::string& value) {
        return std::all_of(value.begin(), value.end(), [](unsigned char ch) { return std::isspace(ch) != 0; });
    };
    if (sourceId == 0 || blank(name) || blank(portionDescription) || price < 0) {
        throw std::invalid_argument("Некорректный снимок строки заказа");
    }
    setQuantity(itemQuantity);
}

// Восстанавливает историческую строку из базы без обращения к текущему меню.
OrderItem OrderItem::restore(std::uint64_t menuItemId, std::string name, std::string portionDescription,
                             std::int64_t unitPriceKopecks, int quantity)
{
    return OrderItem(menuItemId, std::move(name), std::move(portionDescription), unitPriceKopecks, quantity);
}

// Возвращает ID исходной позиции, даже если она уже удалена из меню.
std::uint64_t OrderItem::getMenuItemId() const
{
    return menuItemId;
}

// Возвращает сохранённое название.
std::string OrderItem::getName() const
{
    return name;
}

// Возвращает сохранённое описание порции.
std::string OrderItem::getPortionDescription() const
{
    return portionDescription;
}

// Возвращает цену одной единицы на момент добавления.
std::int64_t OrderItem::getUnitPriceKopecks() const
{
    return unitPriceKopecks;
}

// Возвращает положительное количество единиц.
int OrderItem::getQuantity() const
{
    return quantity;
}

// Вычисляет стоимость строки: цена единицы умножается на количество.
std::int64_t OrderItem::getSubtotalKopecks() const
{
    // setQuantity() проверяет, что произведение помещается в int64_t.
    return unitPriceKopecks * quantity;
}

// Проверяет положительность количества и переполнение стоимости до изменения поля.
void OrderItem::setQuantity(int newQuantity)
{
    if (newQuantity <= 0) {
        throw std::invalid_argument("Количество должно быть больше нуля");
    }
    // Сравниваем с пределом до умножения: переполнение знакового целого недопустимо.
    if (unitPriceKopecks > std::numeric_limits<std::int64_t>::max() / newQuantity) {
        throw std::overflow_error("Сумма строки заказа слишком велика");
    }

    quantity = newQuantity;
}
