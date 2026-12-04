#include "menuitem.h"
#include <cstdint>
#include <string>
#include <stdexcept>

// Конструктор
MenuItem::MenuItem(std::uint64_t itemId,std::string itemName,
                   std::int64_t itemPrice, bool itemAvailable)
    : id(itemId), name(),
    priceKopecks(0), available(itemAvailable)
{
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
    if (newName.empty()) {
        throw std::invalid_argument("Название не должно быть пустым");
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