#pragma once

#include <cstdint>
#include <string>

enum class MenuItemKind
{
    Dish,
    Drink
};

class MenuItem // объект в меню
{
    // Поля
    std::uint64_t id; // id для бд
    std::string name; // Название блюда
    std::int64_t priceKopecks; // цена в копейках
    bool available; // есть или нет

public:
    // Конструктор
    MenuItem(std::uint64_t id, std::string name,
             std::int64_t priceKopecks, bool available);

    virtual ~MenuItem() = default;

    // Методы
    // геттеры
    std::uint64_t getId() const;
    std::string getName() const;
    std::int64_t getPriceKopecks() const;
    bool isAvailable() const;

    // Каждый наследник описывает свою порцию и тип позиции.
    virtual std::string getPortionDescription() const = 0;
    virtual MenuItemKind getKind() const = 0;

    // сеттеры
    void rename(std::string);
    void setPriceKopecks(std::int64_t);
    void setAvailable(bool);

};
