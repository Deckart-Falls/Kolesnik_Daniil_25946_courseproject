#include <gtest/gtest.h>
#include "dish.h"
#include "drink.h"
#include "menu.h"

#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {

void expectInvalidArgument(const std::function<void()>& operation)
{
    EXPECT_THROW(operation(), std::invalid_argument);
}

TEST(MenuTest, Catalog)
{
    Menu menu;
    const Menu& readOnlyMenu = menu;

    EXPECT_TRUE((menu.getItems().empty())) << "New menu must be empty";
    EXPECT_TRUE((menu.findById(1) == nullptr)) << "Empty lookup must return nullptr";
    EXPECT_TRUE((readOnlyMenu.findById(1) == nullptr)) << "Const empty lookup failed";
    EXPECT_TRUE((!menu.removeItem(1))) << "Unknown ID must not be removed";

    auto salad = std::make_unique<Dish>(1, "Салат", 32000, true, 250);
    const MenuItem* originalSalad = salad.get();
    menu.addItem(std::move(salad));
    menu.addItem(std::make_unique<Drink>(2, "Чай", 15000, true, 300, true));

    EXPECT_TRUE((!salad)) << "Ownership must be transferred to Menu";
    EXPECT_TRUE((menu.findById(1) == originalSalad)) << "Menu must own the original object";
    auto view = readOnlyMenu.getItems();
    EXPECT_TRUE((view.size() == 2)) << "Menu must contain both items";
    EXPECT_TRUE((view[0]->getKind() == MenuItemKind::Dish)) << "Dish type was lost";
    EXPECT_TRUE((view[0]->getPortionDescription() == "250 г")) << "Dish virtual call failed";
    EXPECT_TRUE((view[1]->getKind() == MenuItemKind::Drink)) << "Drink type was lost";
    EXPECT_TRUE((view[1]->getPortionDescription() == "300 мл, горячий")) << "Drink virtual call failed";
    view.clear();
    EXPECT_TRUE((menu.getItems().size() == 2)) << "Changing the view must not change Menu";

    auto* found = menu.findById(2);
    EXPECT_TRUE((found != nullptr)) << "Existing ID was not found";
    found->rename("Зелёный чай");
    found->setPriceKopecks(17000);
    found->setAvailable(false);
    EXPECT_TRUE((readOnlyMenu.findById(2)->getName() == "Зелёный чай")) << "Rename failed";
    EXPECT_TRUE((readOnlyMenu.findById(2)->getPriceKopecks() == 17000)) << "Price change failed";
    EXPECT_TRUE((!readOnlyMenu.findById(2)->isAvailable())) << "Availability change failed";

    expectInvalidArgument([&]() { menu.addItem(nullptr); });
    expectInvalidArgument([&]() {
        menu.addItem(std::make_unique<Drink>(1, "Сок", 10000, true, 200, false));
    });
    EXPECT_TRUE((menu.getItems().size() == 2)) << "Rejected additions changed Menu";
    EXPECT_TRUE((menu.findById(1) == originalSalad)) << "Duplicate ID replaced the existing item";
    EXPECT_TRUE((menu.findById(999) == nullptr)) << "Unknown ID must return nullptr";
    EXPECT_TRUE((readOnlyMenu.findById(999) == nullptr)) << "Const unknown lookup failed";
    EXPECT_TRUE((!menu.removeItem(999))) << "Unknown removal must return false";

    EXPECT_TRUE((menu.removeItem(1))) << "Existing removal must return true";
    EXPECT_TRUE((menu.findById(1) == nullptr)) << "Removed item was found";
    EXPECT_TRUE((!menu.removeItem(1))) << "Second removal must return false";
    EXPECT_TRUE((menu.getItems().size() == 1)) << "Wrong size after removal";
    EXPECT_TRUE((menu.findById(2) != nullptr)) << "Removal affected another item";
    EXPECT_TRUE((menu.removeItem(2))) << "Last item removal failed";
    EXPECT_TRUE((menu.getItems().empty())) << "Menu must be empty after removing all items";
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

TEST(MenuTest, Lifetime)
{
    bool removedItemDestroyed = false;
    Menu menu;
    menu.addItem(std::make_unique<TrackedDish>(removedItemDestroyed));
    EXPECT_TRUE((!removedItemDestroyed)) << "Item was destroyed too early";
    EXPECT_TRUE((menu.removeItem(3))) << "Tracked item removal failed";
    EXPECT_TRUE((removedItemDestroyed)) << "Removal must destroy the owned item";

    bool remainingItemDestroyed = false;
    {
        Menu temporaryMenu;
        temporaryMenu.addItem(std::make_unique<TrackedDish>(remainingItemDestroyed));
        EXPECT_TRUE((!remainingItemDestroyed)) << "Owned item was destroyed too early";
    }
    EXPECT_TRUE((remainingItemDestroyed)) << "Menu must destroy its remaining items";
}

} // namespace
