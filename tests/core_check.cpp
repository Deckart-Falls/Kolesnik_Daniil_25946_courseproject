#include "../src/core/menuitem.h"
#include "../src/core/dish.h"
#include "../src/core/drink.h"
#include <cassert>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>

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

    salad.rename("Овощной салат");
    salad.setPriceKopecks(35000);
    salad.setAvailable(false);
    salad.setWeightGrams(300);

    const MenuItem& item = salad;
    assert(item.getName() == "Овощной салат");
    assert(item.getPriceKopecks() == 35000);
    assert(!item.isAvailable());
    assert(salad.getWeightGrams() == 300);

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

int main()
{
    // Проверяем создание объекта
    MenuItem coffee(1, "Кофе", 18000, true);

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
        MenuItem invalidItem(2, "Чай", -100, true);
    }
    catch (const std::invalid_argument&) {
        errorCaught = true;
    }

    assert(errorCaught);

    std::cout << "Validation: OK\n";
    checkDish();
    checkDrink();
    return 0;
}
