#include "../src/core/menuitem.h"
#include "../src/core/dish.h"
#include "../src/core/drink.h"
#include <cassert>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>

static_assert(std::is_abstract_v<MenuItem>, "MenuItem must be abstract");
static_assert(std::has_virtual_destructor_v<MenuItem>,
              "MenuItem must have a virtual destructor");

void expectInvalidArgument(const std::function<void()>& operation)
{
    bool errorCaught = false;
    try {
        operation();
    }
    catch (const std::invalid_argument&) {
        errorCaught = true;
    }

    if (!errorCaught) {
        throw std::runtime_error("Expected std::invalid_argument");
    }
}

void checkDish()
{
    Dish salad(3, "Салат", 32000, true, 250);

    // Общие данные и методы получены от MenuItem.
    assert(salad.getId() == 3);
    assert(salad.getName() == "Салат");
    assert(salad.getPriceKopecks() == 32000);
    assert(salad.isAvailable());
    assert(salad.getWeightGrams() == 250);
    assert(salad.getPortionDescription() == "250 г");
    assert(salad.getKind() == MenuItemKind::Dish);

    salad.rename("Овощной салат");
    salad.setPriceKopecks(35000);
    salad.setAvailable(false);
    salad.setWeightGrams(300);

    const MenuItem& item = salad;
    assert(item.getName() == "Овощной салат");
    assert(item.getPriceKopecks() == 35000);
    assert(!item.isAvailable());
    assert(salad.getWeightGrams() == 300);
    assert(item.getPortionDescription() == "300 г");
    assert(item.getKind() == MenuItemKind::Dish);

    for (int invalidWeight : {0, -1}) {
        expectInvalidArgument([&]() {
            Dish invalidDish(4, "Салат", 32000, true, invalidWeight);
        });
        expectInvalidArgument([&]() { salad.setWeightGrams(invalidWeight); });
        assert(salad.getWeightGrams() == 300);
    }

    expectInvalidArgument([]() { Dish invalidDish(4, "", 32000, true, 250); });
    std::cout << "Dish: OK\n";
}

void checkDrink()
{
    Drink tea(5, "Чай", 15000, true, 300, true);

    assert(tea.getId() == 5);
    assert(tea.getName() == "Чай");
    assert(tea.getPriceKopecks() == 15000);
    assert(tea.isAvailable());
    assert(tea.getVolumeMl() == 300);
    assert(tea.isHot());
    assert(tea.getPortionDescription() == "300 мл, горячий");
    assert(tea.getKind() == MenuItemKind::Drink);

    tea.rename("Холодный чай");
    tea.setPriceKopecks(18000);
    tea.setAvailable(false);
    tea.setVolumeMl(400);
    tea.setHot(false);

    const MenuItem& item = tea;
    assert(item.getName() == "Холодный чай");
    assert(item.getPriceKopecks() == 18000);
    assert(!item.isAvailable());
    assert(tea.getVolumeMl() == 400);
    assert(!tea.isHot());
    assert(item.getPortionDescription() == "400 мл, холодный");
    assert(item.getKind() == MenuItemKind::Drink);

    for (int invalidVolume : {0, -1}) {
        expectInvalidArgument([&]() {
            Drink invalidDrink(6, "Чай", 15000, true, invalidVolume, true);
        });
        expectInvalidArgument([&]() { tea.setVolumeMl(invalidVolume); });
        assert(tea.getVolumeMl() == 400);
    }

    expectInvalidArgument([]() {
        Drink invalidDrink(6, "Чай", -1, true, 300, true);
    });

    // Объект напитка может принадлежать указателю на базовый класс.
    std::unique_ptr<MenuItem> ownedDrink =
        std::make_unique<Drink>(7, "Кофе", 18000, true, 200, true);
    assert(ownedDrink->getName() == "Кофе");

    std::cout << "Drink: OK\n";
}

void checkPolymorphism()
{
    std::vector<std::unique_ptr<MenuItem>> items;
    items.push_back(std::make_unique<Dish>(8, "Суп", 25000, true, 350));
    items.push_back(std::make_unique<Drink>(9, "Сок", 12000, true, 200, false));

    // Вызываем один метод через общий тип, получаем разные реализации.
    assert(items[0]->getKind() == MenuItemKind::Dish);
    assert(items[0]->getPortionDescription() == "350 г");
    assert(items[1]->getKind() == MenuItemKind::Drink);
    assert(items[1]->getPortionDescription() == "200 мл, холодный");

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
        assert(!destroyed);
    }
    assert(destroyed);
    std::cout << "Polymorphism and destruction: OK\n";
}

int main()
{
    // Проверяем создание объекта
    Drink coffee(1, "Кофе", 18000, true, 200, true);

    assert(coffee.getId() == 1);
    assert(coffee.getName() == "Кофе");
    assert(coffee.getPriceKopecks() == 18000);
    assert(coffee.isAvailable() == true);

    std::cout << "Creation: OK\n";

    // Проверяем изменение полей
    coffee.rename("Капучино");
    coffee.setPriceKopecks(22000);
    coffee.setAvailable(false);

    assert(coffee.getName() == "Капучино");
    assert(coffee.getPriceKopecks() == 22000);
    assert(coffee.isAvailable() == false);
    assert(coffee.getId() == 1);

    std::cout << "Changes: OK\n";

    // Проверяем запрет отрицательной цены при создании
    bool errorCaught = false;

    try {
        Drink invalidItem(2, "Чай", -100, true, 300, true);
    }
    catch (const std::invalid_argument&) {
        errorCaught = true;
    }

    assert(errorCaught);

    expectInvalidArgument([]() { Dish item(0, "Салат", 10000, true, 100); });
    expectInvalidArgument([]() { Drink item(0, "Чай", 10000, true, 100, true); });
    for (const std::string& invalidName : {std::string(), std::string(" \t\n\r ")}) {
        expectInvalidArgument([&]() { Dish item(2, invalidName, 10000, true, 100); });
        expectInvalidArgument([&]() { Drink item(2, invalidName, 10000, true, 100, true); });
        expectInvalidArgument([&]() { coffee.rename(invalidName); });
        assert(coffee.getName() == "Капучино");
    }
    expectInvalidArgument([&]() { coffee.setPriceKopecks(-1); });
    assert(coffee.getPriceKopecks() == 22000);
    coffee.setPriceKopecks(0);
    assert(coffee.getPriceKopecks() == 0);

    std::cout << "Validation: OK\n";
    checkDish();
    checkDrink();
    checkPolymorphism();
    return 0;
}
