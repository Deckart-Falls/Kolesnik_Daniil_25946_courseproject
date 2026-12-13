/**
 * @file
 * @brief Реализация класса MenuItem. Абстрактная позиция меню с общими данными блюда и напитка.
 */

#include "menuitem.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <stdexcept>

// Конструктор
// Создаёт общую часть позиции и проверяет ID, название и цену.
MenuItem::MenuItem(std::uint64_t itemId,std::string itemName,
                   std::int64_t itemPrice, bool itemAvailable)
    : id(itemId), name(),
    priceKopecks(0), available(itemAvailable)
{
    if (itemId == 0) {
        throw std::invalid_argument("ID должен быть больше нуля");
    }

    // Используем те же проверки, что и при последующем изменении свойств.
    rename(itemName);
    setPriceKopecks(itemPrice);
}

// Методы
// Геттеры
// Возвращает постоянный идентификатор позиции.
std::uint64_t MenuItem::getId() const
{
    return id;
}

// Возвращает копию названия; исходную строку нельзя изменить через результат.
std::string MenuItem::getName() const
{
    return name;
}

// Возвращает цену одной порции в целых копейках.
std::int64_t MenuItem::getPriceKopecks() const
{
    return priceKopecks;
}

// Показывает, разрешено ли сейчас добавлять позицию в заказ.
bool MenuItem::isAvailable() const
{
    return available;
}

// Сеттеры
// Меняет название после проверки: пустая строка и одни пробелы запрещены.
void MenuItem::rename(std::string newName)
{
    // all_of возвращает true и для пустой строки. unsigned char нужен для корректного вызова isspace.
    const bool blank = std::all_of(newName.begin(), newName.end(),
                                   [](unsigned char ch) {
                                       return std::isspace(ch) != 0;
                                   });
    if (blank) {
        throw std::invalid_argument("Название не должно быть пустым или состоять из пробелов");
    }

    name = newName;
}

// Устанавливает неотрицательную цену; нулевая цена допустима.
void MenuItem::setPriceKopecks(std::int64_t newPriceKopecks)
{
    if (newPriceKopecks < 0) {
        throw std::invalid_argument("Цена не может быть отрицательной");
    }

    priceKopecks = newPriceKopecks;
}

// Меняет доступность, сохраняя позицию в меню и старых заказах.
void MenuItem::setAvailable(bool newAvailable)
{
    available = newAvailable;
}
