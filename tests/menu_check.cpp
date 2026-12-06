#include "dish.h"
#include "drink.h"
#include "menu.h"

#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void expectInvalidArgument(const std::function<void()>& operation)
{
    try {
        operation();
    }
    catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Expected std::invalid_argument");
}

void checkCatalog()
{
    Menu menu;
    const Menu& readOnlyMenu = menu;

    require(menu.getItems().empty(), "New menu must be empty");
    require(menu.findById(1) == nullptr, "Empty lookup must return nullptr");
    require(readOnlyMenu.findById(1) == nullptr, "Const empty lookup failed");
    require(!menu.removeItem(1), "Unknown ID must not be removed");

    auto salad = std::make_unique<Dish>(1, "Салат", 32000, true, 250);
    const MenuItem* originalSalad = salad.get();
    menu.addItem(std::move(salad));
    menu.addItem(std::make_unique<Drink>(2, "Чай", 15000, true, 300, true));

    require(!salad, "Ownership must be transferred to Menu");
    require(menu.findById(1) == originalSalad, "Menu must own the original object");
    auto view = readOnlyMenu.getItems();
    require(view.size() == 2, "Menu must contain both items");
    require(view[0]->getKind() == MenuItemKind::Dish, "Dish type was lost");
    require(view[0]->getPortionDescription() == "250 г", "Dish virtual call failed");
    require(view[1]->getKind() == MenuItemKind::Drink, "Drink type was lost");
    require(view[1]->getPortionDescription() == "300 мл, горячий",
            "Drink virtual call failed");
    view.clear();
    require(menu.getItems().size() == 2, "Changing the view must not change Menu");

    auto* found = menu.findById(2);
    require(found != nullptr, "Existing ID was not found");
    found->rename("Зелёный чай");
    found->setPriceKopecks(17000);
    found->setAvailable(false);
    require(readOnlyMenu.findById(2)->getName() == "Зелёный чай", "Rename failed");
    require(readOnlyMenu.findById(2)->getPriceKopecks() == 17000, "Price change failed");
    require(!readOnlyMenu.findById(2)->isAvailable(), "Availability change failed");

    expectInvalidArgument([&]() { menu.addItem(nullptr); });
    expectInvalidArgument([&]() {
        menu.addItem(std::make_unique<Drink>(1, "Сок", 10000, true, 200, false));
    });
    require(menu.getItems().size() == 2, "Rejected additions changed Menu");
    require(menu.findById(1) == originalSalad, "Duplicate ID replaced the existing item");
    require(menu.findById(999) == nullptr, "Unknown ID must return nullptr");
    require(readOnlyMenu.findById(999) == nullptr, "Const unknown lookup failed");
    require(!menu.removeItem(999), "Unknown removal must return false");

    require(menu.removeItem(1), "Existing removal must return true");
    require(menu.findById(1) == nullptr, "Removed item was found");
    require(!menu.removeItem(1), "Second removal must return false");
    require(menu.getItems().size() == 1, "Wrong size after removal");
    require(menu.findById(2) != nullptr, "Removal affected another item");
    require(menu.removeItem(2), "Last item removal failed");
    require(menu.getItems().empty(), "Menu must be empty after removing all items");
}

class TrackedDish : public Dish
{
public:
    explicit TrackedDish(bool& flag)
        : Dish(3, "Суп", 25000, true, 300), destroyed(flag)
    {
    }

    ~TrackedDish() override { destroyed = true; }

private:
    bool& destroyed;
};

void checkLifetime()
{
    bool removedItemDestroyed = false;
    Menu menu;
    menu.addItem(std::make_unique<TrackedDish>(removedItemDestroyed));
    require(!removedItemDestroyed, "Item was destroyed too early");
    require(menu.removeItem(3), "Tracked item removal failed");
    require(removedItemDestroyed, "Removal must destroy the owned item");

    bool remainingItemDestroyed = false;
    {
        Menu temporaryMenu;
        temporaryMenu.addItem(std::make_unique<TrackedDish>(remainingItemDestroyed));
        require(!remainingItemDestroyed, "Owned item was destroyed too early");
    }
    require(remainingItemDestroyed, "Menu must destroy its remaining items");
}

} // namespace

int main()
{
    try {
        checkCatalog();
        checkLifetime();
        std::cout << "Menu add, lookup, edit, view, remove and ownership: OK\n";
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << "Menu check failed: " << error.what() << '\n';
        return 1;
    }
}
