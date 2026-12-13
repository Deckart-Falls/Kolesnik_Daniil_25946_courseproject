#include <gtest/gtest.h>
#include "../src/core/menuitem.h"
#include "../src/core/dish.h"
#include "../src/core/drink.h"
#include <functional>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>

static_assert(std::is_abstract_v<MenuItem>, "MenuItem must be abstract");
static_assert(std::has_virtual_destructor_v<MenuItem>,
              "MenuItem must have a virtual destructor");

void expectInvalidArgument(const std::function<void()>& operation)
{
    EXPECT_THROW(operation(), std::invalid_argument);
}

TEST(MenuItemTest, Dish)
{
    Dish salad(3, "Салат", 32000, true, 250);

    // Общие данные и методы получены от MenuItem.
    EXPECT_TRUE((salad.getId() == 3));
    EXPECT_TRUE((salad.getName() == "Салат"));
    EXPECT_TRUE((salad.getPriceKopecks() == 32000));
    EXPECT_TRUE((salad.isAvailable()));
    EXPECT_TRUE((salad.getWeightGrams() == 250));
    EXPECT_TRUE((salad.getPortionDescription() == "250 г"));
    EXPECT_TRUE((salad.getKind() == MenuItemKind::Dish));

    salad.rename("Овощной салат");
    salad.setPriceKopecks(35000);
    salad.setAvailable(false);
    salad.setWeightGrams(300);

    const MenuItem& item = salad;
    EXPECT_TRUE((item.getName() == "Овощной салат"));
    EXPECT_TRUE((item.getPriceKopecks() == 35000));
    EXPECT_TRUE((!item.isAvailable()));
    EXPECT_TRUE((salad.getWeightGrams() == 300));
    EXPECT_TRUE((item.getPortionDescription() == "300 г"));
    EXPECT_TRUE((item.getKind() == MenuItemKind::Dish));

    for (int invalidWeight : {0, -1}) {
        expectInvalidArgument([&]() {
            Dish invalidDish(4, "Салат", 32000, true, invalidWeight);
        });
        expectInvalidArgument([&]() { salad.setWeightGrams(invalidWeight); });
        EXPECT_TRUE((salad.getWeightGrams() == 300));
    }

    expectInvalidArgument([]() { Dish invalidDish(4, "", 32000, true, 250); });

}

TEST(MenuItemTest, Drink)
{
    Drink tea(5, "Чай", 15000, true, 300, true);

    EXPECT_TRUE((tea.getId() == 5));
    EXPECT_TRUE((tea.getName() == "Чай"));
    EXPECT_TRUE((tea.getPriceKopecks() == 15000));
    EXPECT_TRUE((tea.isAvailable()));
    EXPECT_TRUE((tea.getVolumeMl() == 300));
    EXPECT_TRUE((tea.isHot()));
    EXPECT_TRUE((tea.getPortionDescription() == "300 мл, горячий"));
    EXPECT_TRUE((tea.getKind() == MenuItemKind::Drink));

    tea.rename("Холодный чай");
    tea.setPriceKopecks(18000);
    tea.setAvailable(false);
    tea.setVolumeMl(400);
    tea.setHot(false);

    const MenuItem& item = tea;
    EXPECT_TRUE((item.getName() == "Холодный чай"));
    EXPECT_TRUE((item.getPriceKopecks() == 18000));
    EXPECT_TRUE((!item.isAvailable()));
    EXPECT_TRUE((tea.getVolumeMl() == 400));
    EXPECT_TRUE((!tea.isHot()));
    EXPECT_TRUE((item.getPortionDescription() == "400 мл, холодный"));
    EXPECT_TRUE((item.getKind() == MenuItemKind::Drink));

    for (int invalidVolume : {0, -1}) {
        expectInvalidArgument([&]() {
            Drink invalidDrink(6, "Чай", 15000, true, invalidVolume, true);
        });
        expectInvalidArgument([&]() { tea.setVolumeMl(invalidVolume); });
        EXPECT_TRUE((tea.getVolumeMl() == 400));
    }

    expectInvalidArgument([]() {
        Drink invalidDrink(6, "Чай", -1, true, 300, true);
    });

    // Объект напитка может принадлежать указателю на базовый класс.
    std::unique_ptr<MenuItem> ownedDrink =
        std::make_unique<Drink>(7, "Кофе", 18000, true, 200, true);
    EXPECT_TRUE((ownedDrink->getName() == "Кофе"));

}

TEST(MenuItemTest, Polymorphism)
{
    std::vector<std::unique_ptr<MenuItem>> items;
    items.push_back(std::make_unique<Dish>(8, "Суп", 25000, true, 350));
    items.push_back(std::make_unique<Drink>(9, "Сок", 12000, true, 200, false));

    // Вызываем один метод через общий тип, получаем разные реализации.
    EXPECT_TRUE((items[0]->getKind() == MenuItemKind::Dish));
    EXPECT_TRUE((items[0]->getPortionDescription() == "350 г"));
    EXPECT_TRUE((items[1]->getKind() == MenuItemKind::Drink));
    EXPECT_TRUE((items[1]->getPortionDescription() == "200 мл, холодный"));

    // Проверяем удаление наследника через указатель на базовый класс.
    bool destroyed = false;
    class TrackedDrink : public Drink
    {
    public:
        explicit TrackedDrink(bool& flag)
            : Drink(10, "Вода", 0, true, 200, false), destroyed(flag)
        {
        }

        ~TrackedDrink() override { destroyed = true; }

    private:
        bool& destroyed;
    };

    {
        std::unique_ptr<MenuItem> item = std::make_unique<TrackedDrink>(destroyed);
        EXPECT_TRUE((!destroyed));
    }
    EXPECT_TRUE((destroyed));

}

class CoffeeTest : public ::testing::Test
{
protected:
    std::unique_ptr<Drink> coffee;
    void SetUp() override { coffee = std::make_unique<Drink>(1, "Кофе", 18000, true, 200, true); }
    void TearDown() override { coffee.reset(); }
};

TEST_F(CoffeeTest, Creation)
{
    EXPECT_EQ(coffee->getId(), 1u);
    EXPECT_EQ(coffee->getName(), "Кофе");
    EXPECT_EQ(coffee->getPriceKopecks(), 18000);
    EXPECT_TRUE(coffee->isAvailable());
}

TEST_F(CoffeeTest, Modification)
{
    coffee->rename("Капучино");
    coffee->setPriceKopecks(22000);
    coffee->setAvailable(false);
    EXPECT_EQ(coffee->getName(), "Капучино");
    EXPECT_EQ(coffee->getPriceKopecks(), 22000);
    EXPECT_FALSE(coffee->isAvailable());
    EXPECT_EQ(coffee->getId(), 1u);
}

TEST_F(CoffeeTest, ValidationPreservesOriginalValues)
{
    EXPECT_THROW((Drink{2, "Чай", -100, true, 300, true}), std::invalid_argument);
    EXPECT_THROW((Dish{0, "Салат", 10000, true, 100}), std::invalid_argument);
    EXPECT_THROW((Drink{0, "Чай", 10000, true, 100, true}), std::invalid_argument);
    for (const std::string& invalid : {std::string(), std::string(" \t\n\r ")}) {
        EXPECT_THROW((Dish{2, invalid, 10000, true, 100}), std::invalid_argument);
        EXPECT_THROW((Drink{2, invalid, 10000, true, 100, true}), std::invalid_argument);
        EXPECT_THROW(coffee->rename(invalid), std::invalid_argument);
        EXPECT_EQ(coffee->getName(), "Кофе");
    }
    EXPECT_THROW(coffee->setPriceKopecks(-1), std::invalid_argument);
    EXPECT_EQ(coffee->getPriceKopecks(), 18000);
    coffee->setPriceKopecks(0);
    EXPECT_EQ(coffee->getPriceKopecks(), 0);
}
