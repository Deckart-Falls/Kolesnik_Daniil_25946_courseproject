#include "menuitem.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <stdexcept>

// Конструктор
MenuItem::MenuItem(std::uint64_t itemId,std::string itemName,
                   std::int64_t itemPrice, bool itemAvailable)
    : id(itemId), name(),
    priceKopecks(0), available(itemAvailable)
{
    if (itemId == 0) {
        throw std::invalid_argument("ID должен быть больше нуля");
    }

    rename(itemName);
    setPriceKopecks(itemPrice);
}

// Методы
// Геттеры
std::uint64_t MenuItem::getId() const
{
    return id;
}

std::string MenuItem::getName() const
{
    return name;
}

std::int64_t MenuItem::getPriceKopecks() const
{
    return priceKopecks;
}

bool MenuItem::isAvailable() const
{
    return available;
}

// Сеттеры
void MenuItem::rename(std::string newName)
{
    const bool blank = std::all_of(newName.begin(), newName.end(),
                                   [](unsigned char ch) {
                                       return std::isspace(ch) != 0;
                                   });
    if (blank) {
        throw std::invalid_argument("Название не должно быть пустым или состоять из пробелов");
    }

    name = newName;
}

void MenuItem::setPriceKopecks(std::int64_t newPriceKopecks)
{
    if (newPriceKopecks < 0) {
        throw std::invalid_argument("Цена не может быть отрицательной");
    }

    priceKopecks = newPriceKopecks;
}

void MenuItem::setAvailable(bool newAvailable)
{
    available = newAvailable;
}
