/**
 * @file
 * @brief Реализация класса Drink. Напиток: наследует MenuItem и хранит объём и способ подачи.
 */

#include "drink.h"

#include <stdexcept>

// Создаёт общую часть позиции, проверяет объём и запоминает способ подачи.
Drink::Drink(std::uint64_t itemId, std::string itemName,
             std::int64_t itemPrice, bool itemAvailable,
             int itemVolumeMl, bool itemHot)
    : MenuItem(itemId, itemName, itemPrice, itemAvailable),
      volumeMl(0),
      hot(itemHot)
{
    setVolumeMl(itemVolumeMl);
}

// Возвращает объём одной порции в миллилитрах.
int Drink::getVolumeMl() const
{
    return volumeMl;
}

// Возвращает true для горячей подачи и false для холодной.
bool Drink::isHot() const
{
    return hot;
}

// Формирует текст с объёмом и способом подачи.
std::string Drink::getPortionDescription() const
{
    return std::to_string(volumeMl) + " мл, "
           + (hot ? "горячий" : "холодный");
}

// Возвращает признак напитка.
MenuItemKind Drink::getKind() const
{
    return MenuItemKind::Drink;
}

// Меняет объём после проверки положительного значения.
void Drink::setVolumeMl(int newVolumeMl)
{
    if (newVolumeMl <= 0) {
        throw std::invalid_argument("Объём напитка должен быть больше нуля");
    }

    volumeMl = newVolumeMl;
}

// Меняет признак горячей подачи.
void Drink::setHot(bool newHot)
{
    hot = newHot;
}
