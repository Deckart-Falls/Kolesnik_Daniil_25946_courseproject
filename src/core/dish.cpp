/**
 * @file
 * @brief Реализация класса Dish. Блюдо: наследует общие свойства MenuItem и добавляет массу порции.
 */

#include "dish.h"

#include <stdexcept>

// Передаёт общие параметры базовому классу и проверяет массу порции.
Dish::Dish(std::uint64_t itemId, std::string itemName,
           std::int64_t itemPrice, bool itemAvailable, int itemWeightGrams)
    : MenuItem(itemId, itemName, itemPrice, itemAvailable),
      weightGrams(0)
{
    setWeightGrams(itemWeightGrams);
}

// Возвращает массу одной порции в граммах.
int Dish::getWeightGrams() const
{
    return weightGrams;
}

// Формирует описание порции для таблицы заказа и чека.
std::string Dish::getPortionDescription() const
{
    return std::to_string(weightGrams) + " г";
}

// Возвращает признак блюда без анализа текстового названия.
MenuItemKind Dish::getKind() const
{
    return MenuItemKind::Dish;
}

// Меняет массу; нулевая и отрицательная масса запрещены.
void Dish::setWeightGrams(int newWeightGrams)
{
    if (newWeightGrams <= 0) {
        throw std::invalid_argument("Масса порции должна быть больше нуля");
    }

    weightGrams = newWeightGrams;
}
