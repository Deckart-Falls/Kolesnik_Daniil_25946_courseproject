#include <gtest/gtest.h>
#include "dish.h"
#include "drink.h"
#include "menu.h"
#include "orderitem.h"

#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>

namespace {

void expectInvalidArgument(const std::function<void()>& operation)
{
    EXPECT_THROW(operation(), std::invalid_argument);
}

void expectOverflow(const std::function<void()>& operation)
{
    EXPECT_THROW(operation(), std::overflow_error);
}

TEST(OrderItemTest, CreationAndSnapshot)
{
    Dish salad(1, "Салат", 32000, true, 250);
    OrderItem line(salad, 3);

    EXPECT_TRUE((line.getMenuItemId() == 1)) << "Wrong source ID";
    EXPECT_TRUE((line.getName() == "Салат")) << "Wrong name";
    EXPECT_TRUE((line.getPortionDescription() == "250 г")) << "Wrong portion";
    EXPECT_TRUE((line.getUnitPriceKopecks() == 32000)) << "Wrong unit price";
    EXPECT_TRUE((line.getQuantity() == 3)) << "Wrong quantity";
    EXPECT_TRUE((line.getSubtotalKopecks() == 96000)) << "Wrong subtotal";

    salad.rename("Другой салат");
    salad.setPriceKopecks(40000);
    salad.setWeightGrams(300);
    salad.setAvailable(false);
    EXPECT_TRUE((line.getName() == "Салат")) << "Catalog rename changed the snapshot";
    EXPECT_TRUE((line.getUnitPriceKopecks() == 32000)) << "Catalog price changed the snapshot";
    EXPECT_TRUE((line.getPortionDescription() == "250 г")) << "Catalog portion changed the snapshot";
    EXPECT_TRUE((line.getSubtotalKopecks() == 96000)) << "Snapshot subtotal changed";

    line.setQuantity(2);
    EXPECT_TRUE((line.getQuantity() == 2)) << "Quantity was not updated";
    EXPECT_TRUE((line.getSubtotalKopecks() == 64000)) << "Subtotal was not recalculated";

    Drink tea(2, "Чай", 15000, true, 300, true);
    OrderItem teaLine(tea, 2);
    tea.setVolumeMl(400);
    tea.setHot(false);
    EXPECT_TRUE((teaLine.getMenuItemId() == 2)) << "Drink source ID was lost";
    EXPECT_TRUE((teaLine.getName() == "Чай")) << "Drink name was lost";
    EXPECT_TRUE((teaLine.getPortionDescription() == "300 мл, горячий")) << "Drink snapshot changed";
    EXPECT_TRUE((teaLine.getSubtotalKopecks() == 30000)) << "Wrong drink subtotal";
}

TEST(OrderItemTest, SourceLifetime)
{
    Menu menu;
    menu.addItem(std::make_unique<Drink>(3, "Кофе", 18000, true, 200, true));
    OrderItem line(*menu.findById(3), 2);
    EXPECT_TRUE((menu.removeItem(3))) << "Source removal failed";
    EXPECT_TRUE((line.getName() == "Кофе")) << "Snapshot depends on the source lifetime";
    EXPECT_TRUE((line.getPortionDescription() == "200 мл, горячий")) << "Portion was lost";
    EXPECT_TRUE((line.getSubtotalKopecks() == 36000)) << "Subtotal was lost after deletion";

    OrderItem detached = []() {
        Dish temporaryDish(4, "Суп", 25000, true, 350);
        return OrderItem(temporaryDish, 2);
    }();
    EXPECT_TRUE((detached.getName() == "Суп")) << "Destroyed source corrupted the line";
    EXPECT_TRUE((detached.getSubtotalKopecks() == 50000)) << "Destroyed source corrupted the subtotal";
}

TEST(OrderItemTest, QuantityAndOverflow)
{
    Dish salad(5, "Салат", 32000, true, 250);
    OrderItem line(salad, 2);
    for (int invalidQuantity : {0, -1, std::numeric_limits<int>::min()}) {
        expectInvalidArgument([&]() { OrderItem invalidLine(salad, invalidQuantity); });
        expectInvalidArgument([&]() { line.setQuantity(invalidQuantity); });
        EXPECT_TRUE((line.getQuantity() == 2)) << "Rejected quantity changed the line";
        EXPECT_TRUE((line.getSubtotalKopecks() == 64000)) << "Rejected quantity changed the subtotal";
    }

    const auto maximum = std::numeric_limits<std::int64_t>::max();
    Dish expensive(6, "Большой набор", maximum, true, 1000);
    OrderItem maximumLine(expensive, 1);
    EXPECT_TRUE((maximumLine.getSubtotalKopecks() == maximum)) << "Maximum int64 subtotal failed";
    expectOverflow([&]() { OrderItem invalidLine(expensive, 2); });
    expectOverflow([&]() { maximumLine.setQuantity(2); });
    EXPECT_TRUE((maximumLine.getQuantity() == 1)) << "Overflow changed the quantity";
    EXPECT_TRUE((maximumLine.getSubtotalKopecks() == maximum)) << "Overflow changed the subtotal";

    Dish boundary(7, "Набор", maximum / 2, true, 1000);
    OrderItem boundaryLine(boundary, 2);
    EXPECT_TRUE((boundaryLine.getSubtotalKopecks() == maximum - 1)) << "Safe boundary was rejected";
    boundary.setPriceKopecks(maximum / 2 + 1);
    expectOverflow([&]() { OrderItem invalidLine(boundary, 2); });

    Drink water(8, "Вода", 0, true, 200, false);
    OrderItem freeLine(water, std::numeric_limits<int>::max());
    EXPECT_TRUE((freeLine.getSubtotalKopecks() == 0)) << "Zero price must remain valid";
}

} // namespace
