#include <gtest/gtest.h>
#include "discount.h"
#include "dish.h"
#include "fixeddiscount.h"
#include "order.h"
#include "percentagediscount.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

template<class Exception, class Operation>
void expectException(Operation operation)
{
    EXPECT_THROW(operation(), Exception);
}

TEST(DiscountTest, Percentage)
{
    const PercentageDiscount tenPercent(10);
    const Discount& strategy = tenPercent;
    EXPECT_TRUE((strategy.getKind() == DiscountKind::Percentage)) << "Wrong percentage kind";
    EXPECT_TRUE((strategy.getValue() == 10)) << "Wrong percentage value";
    EXPECT_TRUE((strategy.calculateKopecks(50000) == 5000)) << "Wrong percentage discount";
    EXPECT_TRUE((strategy.calculateKopecks(104) == 10)) << "Rounding below half failed";
    EXPECT_TRUE((strategy.calculateKopecks(105) == 11)) << "Half must round up";
    EXPECT_TRUE((strategy.calculateKopecks(106) == 11)) << "Rounding above half failed";

    // На малых суммах прямое умножение безопасно: независимая проверка формулы.
    for (int percent = 0; percent <= 100; ++percent) {
        PercentageDiscount discount(percent);
        for (std::int64_t subtotal = 0; subtotal <= 1000; ++subtotal) {
            const auto expected = (subtotal * percent + 50) / 100;
            EXPECT_TRUE((discount.calculateKopecks(subtotal) == expected)) << "Percentage rounding mismatch";
        }
    }

    const auto maximum = std::numeric_limits<std::int64_t>::max();
    EXPECT_TRUE((PercentageDiscount(0).calculateKopecks(maximum) == 0)) << "Zero percent boundary";
    EXPECT_TRUE((PercentageDiscount(100).calculateKopecks(maximum) == maximum)) << "100 percent boundary";
    EXPECT_TRUE((PercentageDiscount(10).calculateKopecks(maximum) == 922337203685477581LL)) << "10 percent overflow or rounding error";
    EXPECT_TRUE((PercentageDiscount(50).calculateKopecks(maximum) == 4611686018427387904LL)) << "50 percent overflow or rounding error";

    for (int percent : {-1, 101, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()}) {
        expectException<std::invalid_argument>([=] { PercentageDiscount invalid(percent); });
    }
    for (std::int64_t subtotal : {std::int64_t{-1}, std::numeric_limits<std::int64_t>::min()}) {
        expectException<std::invalid_argument>([=] { PercentageDiscount(0).calculateKopecks(subtotal); });
        expectException<std::invalid_argument>([=] { PercentageDiscount(100).calculateKopecks(subtotal); });
    }

}

TEST(DiscountTest, Fixed)
{
    const FixedDiscount fixed(7000);
    const Discount& strategy = fixed;
    EXPECT_TRUE((strategy.getKind() == DiscountKind::Fixed)) << "Wrong fixed kind";
    EXPECT_TRUE((strategy.getValue() == 7000)) << "Wrong fixed value";
    EXPECT_TRUE((strategy.calculateKopecks(50000) == 7000)) << "Wrong fixed discount";
    EXPECT_TRUE((strategy.calculateKopecks(7000) == 7000)) << "Equal subtotal failed";
    EXPECT_TRUE((strategy.calculateKopecks(5000) == 5000)) << "Discount must be capped by subtotal";
    EXPECT_TRUE((strategy.calculateKopecks(0) == 0)) << "Empty subtotal discount";
    EXPECT_TRUE((FixedDiscount(0).calculateKopecks(50000) == 0)) << "Zero fixed discount";
    const auto maximum = std::numeric_limits<std::int64_t>::max();
    EXPECT_TRUE((FixedDiscount(maximum).calculateKopecks(maximum) == maximum)) << "Maximum fixed boundary";
    EXPECT_TRUE((FixedDiscount(maximum).calculateKopecks(1) == 1)) << "Maximum fixed cap";
    for (std::int64_t negative : {std::int64_t{-1}, std::numeric_limits<std::int64_t>::min()}) {
        expectException<std::invalid_argument>([=] { FixedDiscount invalid(negative); });
        expectException<std::invalid_argument>([&] { fixed.calculateKopecks(negative); });
    }

}

TEST(DiscountTest, StrategyReplacement)
{
    Dish dish(1, "Набор", 50000, true, 500);
    Order order(1, 3);
    EXPECT_TRUE((order.getDiscount() == nullptr)) << "New order already has a discount";
    EXPECT_TRUE((order.getDiscountKopecks() == 0 && order.getTotalKopecks() == 0)) << "Empty order total";
    order.addItem(dish, 1);
    EXPECT_TRUE((order.getTotalKopecks() == 50000)) << "Total without discount";

    order.setDiscount(std::make_unique<PercentageDiscount>(10));
    EXPECT_TRUE((order.getDiscount()->getKind() == DiscountKind::Percentage)) << "Percentage not installed";
    EXPECT_TRUE((order.getDiscountKopecks() == 5000)) << "Wrong order percentage discount";
    EXPECT_TRUE((order.getTotalKopecks() == 45000)) << "Wrong order percentage total";

    order.setDiscount(std::make_unique<FixedDiscount>(7000));
    EXPECT_TRUE((order.getDiscount()->getKind() == DiscountKind::Fixed)) << "Fixed strategy not installed";
    EXPECT_TRUE((order.getDiscount()->getValue() == 7000)) << "Fixed parameter not preserved";
    EXPECT_TRUE((order.getDiscountKopecks() == 7000 && order.getTotalKopecks() == 43000)) << "Replacement accumulated discounts";
    EXPECT_TRUE((order.getSubtotalKopecks() == 50000)) << "Discount changed the subtotal";

    order.clearDiscount();
    order.clearDiscount();
    EXPECT_TRUE((order.getDiscount() == nullptr && order.getDiscountKopecks() == 0)) << "Clear did not remove the strategy";
    EXPECT_TRUE((order.getTotalKopecks() == 50000)) << "Clear did not restore the total";
    order.setDiscount(std::make_unique<PercentageDiscount>(100));
    EXPECT_TRUE((order.getTotalKopecks() == 0)) << "100 percent total must be zero";
    order.setDiscount(nullptr);
    EXPECT_TRUE((order.getTotalKopecks() == 50000)) << "nullptr must remove the discount";

}

TEST(DiscountTest, Recalculation)
{
    Dish dish(2, "Блюдо", 5000, true, 200);
    Order order(2, 1);
    order.setDiscount(std::make_unique<FixedDiscount>(7000));
    EXPECT_TRUE((order.getTotalKopecks() == 0)) << "Discount on empty order";
    order.addItem(dish, 1);
    EXPECT_TRUE((order.getDiscountKopecks() == 5000 && order.getTotalKopecks() == 0)) << "Fixed cap in Order";
    order.changeQuantity(0, 2);
    EXPECT_TRUE((order.getTotalKopecks() == 3000)) << "Fixed total not recalculated after quantity change";
    order.setDiscount(std::make_unique<PercentageDiscount>(10));
    EXPECT_TRUE((order.getTotalKopecks() == 9000)) << "Percentage total after replacement";
    order.addItem(dish, 1);
    EXPECT_TRUE((order.getTotalKopecks() == 13500)) << "Percentage total after add";
    EXPECT_TRUE((order.getItems().size() == 1 && order.getItems()[0].getQuantity() == 3)) << "Discounted repeated item did not merge";
    Dish anotherDish(4, "Другая позиция", 5000, true, 200);
    order.addItem(anotherDish, 1);
    EXPECT_TRUE((order.getTotalKopecks() == 18000)) << "Percentage total after another item";
    order.removeItem(0);
    EXPECT_TRUE((order.getTotalKopecks() == 4500)) << "Percentage total after remove";
    order.removeItem(0);
    EXPECT_TRUE((order.getTotalKopecks() == 0)) << "Discounted empty total";

    dish.setPriceKopecks(105);
    order.addItem(dish, 1);
    EXPECT_TRUE((order.getDiscountKopecks() == 11 && order.getTotalKopecks() == 94)) << "Rounded order total";
    const auto maximum = std::numeric_limits<std::int64_t>::max();
    Dish expensive(3, "Набор", maximum, true, 1000);
    Order boundary(3, 1);
    boundary.addItem(expensive, 1);
    boundary.setDiscount(std::make_unique<PercentageDiscount>(100));
    EXPECT_TRUE((boundary.getTotalKopecks() == 0)) << "Boundary percentage order total";
    boundary.setDiscount(std::make_unique<FixedDiscount>(maximum));
    EXPECT_TRUE((boundary.getTotalKopecks() == 0)) << "Boundary fixed order total";

}

// Тестовые стратегии живут только в tests/. Они проверяют контракт и владение.
class InvalidDiscount final : public Discount
{
public:
    explicit InvalidDiscount(std::int64_t result) : result(result) {}
    std::int64_t calculateKopecks(std::int64_t) const override { return result; }
    DiscountKind getKind() const override { return DiscountKind::Fixed; }
    std::int64_t getValue() const override { return result; }
private:
    std::int64_t result;
};

class ThrowingDiscount final : public Discount
{
public:
    std::int64_t calculateKopecks(std::int64_t) const override
    {
        throw std::runtime_error("Test strategy failure");
    }
    DiscountKind getKind() const override { return DiscountKind::Fixed; }
    std::int64_t getValue() const override { return 0; }
};

class TrackedDiscount final : public Discount
{
public:
    explicit TrackedDiscount(int& destroyed) : destroyed(destroyed) {}
    ~TrackedDiscount() override { ++destroyed; }
    std::int64_t calculateKopecks(std::int64_t subtotal) const override { return std::min(subtotal, std::int64_t{1}); }
    DiscountKind getKind() const override { return DiscountKind::Fixed; }
    std::int64_t getValue() const override { return 1; }
private:
    int& destroyed;
};

TEST(DiscountTest, FailureAndOwnership)
{
    static_assert(std::is_abstract_v<Discount> && std::has_virtual_destructor_v<Discount>);
    static_assert(!std::is_copy_constructible_v<Order>);
    static_assert(std::is_nothrow_move_constructible_v<Order>);
    Dish dish(4, "Блюдо", 50000, true, 200);
    Order order(4, 2);
    order.addItem(dish, 1);
    order.setDiscount(std::make_unique<PercentageDiscount>(10));
    const auto* previous = order.getDiscount();
    for (auto invalid : {std::int64_t{-1}, std::int64_t{50001}}) {
        expectException<std::logic_error>([&] {
            order.setDiscount(std::make_unique<InvalidDiscount>(invalid));
        });
        EXPECT_TRUE((order.getDiscount() == previous && order.getTotalKopecks() == 45000)) << "Invalid strategy replaced the previous one";
    }
    expectException<std::runtime_error>([&] { order.setDiscount(std::make_unique<ThrowingDiscount>()); });
    EXPECT_TRUE((order.getDiscount() == previous && order.getTotalKopecks() == 45000)) << "Throwing strategy changed the order";

    int destroyed = 0;
    {
        Order owner(5, 1);
        owner.setDiscount(std::make_unique<TrackedDiscount>(destroyed));
        owner.setDiscount(std::make_unique<TrackedDiscount>(destroyed));
        EXPECT_TRUE((destroyed == 1)) << "Replacement did not destroy the old strategy";
        owner.clearDiscount();
        EXPECT_TRUE((destroyed == 2)) << "Clear did not destroy the strategy";
        owner.setDiscount(std::make_unique<TrackedDiscount>(destroyed));
        std::vector<Order> orders;
        orders.push_back(std::move(owner));
        orders.emplace_back(6, 2);
        EXPECT_TRUE((orders[0].getDiscount() != nullptr)) << "Move lost the strategy";
        EXPECT_TRUE((destroyed == 2)) << "Move destroyed the strategy prematurely";
    }
    EXPECT_TRUE((destroyed == 3)) << "Order destruction did not destroy the strategy exactly once";

}

} // namespace
