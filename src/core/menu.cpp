#include "menu.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

void Menu::addItem(std::unique_ptr<MenuItem> item)
{
    if (!item) {
        throw std::invalid_argument("Нельзя добавить пустую позицию меню");
    }
    if (findById(item->getId()) != nullptr) {
        throw std::invalid_argument("Позиция с таким ID уже есть в меню");
    }

    items.push_back(std::move(item));
}

MenuItem* Menu::findById(std::uint64_t id)
{
    const auto found = std::find_if(items.begin(), items.end(),
                                    [id](const auto& item) {
                                        return item->getId() == id;
                                    });
    return found == items.end() ? nullptr : found->get();
}

const MenuItem* Menu::findById(std::uint64_t id) const
{
    const auto found = std::find_if(items.begin(), items.end(),
                                    [id](const auto& item) {
                                        return item->getId() == id;
                                    });
    return found == items.end() ? nullptr : found->get();
}

bool Menu::removeItem(std::uint64_t id)
{
    const auto found = std::find_if(items.begin(), items.end(),
                                    [id](const auto& item) {
                                        return item->getId() == id;
                                    });
    if (found == items.end()) {
        return false;
    }

    items.erase(found);
    return true;
}

std::vector<const MenuItem*> Menu::getItems() const
{
    std::vector<const MenuItem*> result;
    result.reserve(items.size());
    for (const auto& item : items) {
        result.push_back(item.get());
    }
    return result;
}
