#pragma once

#include "menuitem.h"

#include <cstdint>
#include <memory>
#include <vector>

class Menu
{
public:
    Menu() = default;

    void addItem(std::unique_ptr<MenuItem> item);

    MenuItem* findById(std::uint64_t id);
    const MenuItem* findById(std::uint64_t id) const;

    bool removeItem(std::uint64_t id);

    // Указатели предназначены только для чтения; владельцем остаётся Menu.
    // Указатель становится недействительным после удаления позиции или Menu.
    std::vector<const MenuItem*> getItems() const;

private:
    std::vector<std::unique_ptr<MenuItem>> items;
};
