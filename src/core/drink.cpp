#include "drink.h"

#include <stdexcept>

Drink::Drink(std::uint64_t itemId, std::string itemName,
             std::int64_t itemPrice, bool itemAvailable,
             int itemVolumeMl, bool itemHot)
    : MenuItem(itemId, itemName, itemPrice, itemAvailable),
      volumeMl(0),
      hot(itemHot)
{
    setVolumeMl(itemVolumeMl);
}

int Drink::getVolumeMl() const
{
    return volumeMl;
}

bool Drink::isHot() const
{
    return hot;
}

std::string Drink::getPortionDescription() const
{
    return std::to_string(volumeMl) + " мл, "
           + (hot ? "горячий" : "холодный");
}

MenuItemKind Drink::getKind() const
{
    return MenuItemKind::Drink;
}

void Drink::setVolumeMl(int newVolumeMl)
{
    if (newVolumeMl <= 0) {
        throw std::invalid_argument("Объём напитка должен быть больше нуля");
    }

    volumeMl = newVolumeMl;
}

void Drink::setHot(bool newHot)
{
    hot = newHot;
}
