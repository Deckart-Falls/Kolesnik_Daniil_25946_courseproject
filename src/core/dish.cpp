#include "dish.h"

#include <stdexcept>

Dish::Dish(std::uint64_t itemId, std::string itemName,
           std::int64_t itemPrice, bool itemAvailable, int itemWeightGrams)
    : MenuItem(itemId, itemName, itemPrice, itemAvailable),
      weightGrams(0)
{
    setWeightGrams(itemWeightGrams);
}

int Dish::getWeightGrams() const
{
    return weightGrams;
}

std::string Dish::getPortionDescription() const
{
    return std::to_string(weightGrams) + " г";
}

MenuItemKind Dish::getKind() const
{
    return MenuItemKind::Dish;
}

void Dish::setWeightGrams(int newWeightGrams)
{
    if (newWeightGrams <= 0) {
        throw std::invalid_argument("Масса порции должна быть больше нуля");
    }

    weightGrams = newWeightGrams;
}
