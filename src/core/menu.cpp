/**
 * @file
 * @brief Реализация класса Menu. Каталог, владеющий блюдами и напитками через общий тип MenuItem.
 */

#include "menu.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

// Принимает владение позицией; nullptr и повторный ID вызывают исключение.
void Menu::addItem(std::unique_ptr<MenuItem> item)
{
    if (!item) {
        throw std::invalid_argument("Нельзя добавить пустую позицию меню");
    }
    if (findById(item->getId()) != nullptr) {
        throw std::invalid_argument("Позиция с таким ID уже есть в меню");
    }

    // std::move передаёт владение объектом в контейнер; копирование unique_ptr запрещено.
    items.push_back(std::move(item));
}

// Ищет позицию; nullptr означает отсутствие. Владение указателем остаётся у меню.
MenuItem* Menu::findById(std::uint64_t id)
{
    const auto found = std::find_if(items.begin(), items.end(),
                                    [id](const auto& item) {
                                        return item->getId() == id;
                                    });
    return found == items.end() ? nullptr : found->get();
}

// Ищет позицию; nullptr означает отсутствие. Владение указателем остаётся у меню.
const MenuItem* Menu::findById(std::uint64_t id) const
{
    const auto found = std::find_if(items.begin(), items.end(),
                                    [id](const auto& item) {
                                        return item->getId() == id;
                                    });
    return found == items.end() ? nullptr : found->get();
}

// Удаляет позицию и освобождает объект; возвращает false, если ID не найден.
bool Menu::removeItem(std::uint64_t id)
{
    const auto found = std::find_if(items.begin(), items.end(),
                                    [id](const auto& item) {
                                        return item->getId() == id;
                                    });
    if (found == items.end()) {
        return false;
    }

    // Удаление unique_ptr одновременно уничтожает конкретный объект Dish или Drink.
    items.erase(found);
    return true;
}

// Возвращает указатели только для чтения; сами объекты по-прежнему принадлежат меню.
std::vector<const MenuItem*> Menu::getItems() const
{
    std::vector<const MenuItem*> result;
    // Заранее выделяем место под указатели; копий самих блюд и напитков здесь нет.
    result.reserve(items.size());
    for (const auto& item : items) {
        result.push_back(item.get());
    }
    return result;
}
