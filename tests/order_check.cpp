#include <gtest/gtest.h>
#include "dish.h"
#include "drink.h"
#include "menu.h"
#include "order.h"

#include <chrono>
#include <cstddef>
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

std::int64_t nowSeconds()
{
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

class OrderTest : public ::testing::Test
{
protected:
    Dish salad{1, "Салат", 32000, true, 250};
    Drink tea{2, "Чай", 15000, true, 300, true};
    std::unique_ptr<Order> activeOrder;
    void SetUp() override { activeOrder = std::make_unique<Order>(2, 3); }
    void TearDown() override { activeOrder.reset(); }
};

TEST_F(OrderTest, Creation)
{
    static_assert(std::is_same_v<decltype(std::declval<Order&>().getItems()),
                                const std::vector<OrderItem>&>,
                  "Order lines must not be editable through getItems()");
    const auto before = nowSeconds();
    const Order order(1, 3);
    const auto after = nowSeconds();
    EXPECT_TRUE((order.getId() == 1)) << "Wrong order ID";
    EXPECT_TRUE((order.getTableNumber() == 3)) << "Wrong table";
    EXPECT_TRUE((order.getCreatedAtUnixSeconds() >= before &&
            order.getCreatedAtUnixSeconds() <= after)) << "Wrong creation time";
    EXPECT_TRUE((order.getItems().empty())) << "New order is not empty";
    EXPECT_TRUE((order.getSubtotalKopecks() == 0)) << "Empty order has a nonzero subtotal";
    expectException<std::invalid_argument>([] { Order invalid(0, 3); });
    for (int table : {0, -1, std::numeric_limits<int>::min()}) {
        expectException<std::invalid_argument>([table] { Order invalid(1, table); });
    }

}

TEST_F(OrderTest, Editing)
{
    auto& order = *activeOrder;
    const auto createdAt = order.getCreatedAtUnixSeconds();

    order.addItem(salad, 1);
    order.addItem(tea, 2);
    EXPECT_TRUE((order.getItems().size() == 2)) << "Missing order lines";
    EXPECT_TRUE((order.getSubtotalKopecks() == 62000)) << "Wrong initial subtotal";
    order.changeQuantity(0, 2);
    EXPECT_TRUE((order.getItems()[0].getQuantity() == 2)) << "Quantity not updated";
    EXPECT_TRUE((order.getItems()[1].getQuantity() == 2)) << "Another line was modified";
    EXPECT_TRUE((order.getSubtotalKopecks() == 94000)) << "Wrong updated subtotal";

    order.removeItem(1);
    EXPECT_TRUE((order.getItems().size() == 1)) << "Removal failed";
    EXPECT_TRUE((order.getItems()[0].getMenuItemId() == 1)) << "Wrong line removed";
    EXPECT_TRUE((order.getSubtotalKopecks() == 64000)) << "Wrong subtotal after removal";
    order.removeItem(0);
    EXPECT_TRUE((order.getItems().empty())) << "Last line was not removed";
    EXPECT_TRUE((order.getSubtotalKopecks() == 0)) << "Empty subtotal was not restored";
    EXPECT_TRUE((order.getCreatedAtUnixSeconds() == createdAt)) << "Creation time changed";

    order.addItem(tea, 1);
    order.addItem(salad, 1);
    order.removeItem(0);
    EXPECT_TRUE((order.getItems()[0].getMenuItemId() == 1)) << "Indices did not shift after removal";
    order.changeQuantity(0, 3);
    EXPECT_TRUE((order.getSubtotalKopecks() == 96000)) << "Shifted line could not be edited";

}

TEST_F(OrderTest, SnapshotsAndLifetime)
{
    Order order(3, 5);
    {
        Menu menu;
        menu.addItem(std::make_unique<Dish>(7, "Салат", 32000, true, 250));
        auto* salad = menu.findById(7);
        order.addItem(*salad, 1);
        salad->setPriceKopecks(35000);
        salad->rename("Салат большой");
        order.addItem(*salad, 2);

        EXPECT_TRUE((order.getItems().size() == 2)) << "Repeated product was merged";
        EXPECT_TRUE((order.getItems()[0].getUnitPriceKopecks() == 32000)) << "Old price changed";
        EXPECT_TRUE((order.getItems()[1].getUnitPriceKopecks() == 35000)) << "New price was lost";
        EXPECT_TRUE((order.getItems()[0].getName() == "Салат")) << "Old name changed";
        EXPECT_TRUE((order.getItems()[1].getName() == "Салат большой")) << "New name was lost";
        EXPECT_TRUE((menu.removeItem(7))) << "Source removal failed";
    }
    EXPECT_TRUE((order.getSubtotalKopecks() == 102000)) << "Order depends on catalog lifetime";
    order.changeQuantity(0, 2);
    EXPECT_TRUE((order.getSubtotalKopecks() == 134000)) << "Snapshot price was not preserved";
    EXPECT_TRUE((order.getItems()[1].getQuantity() == 2)) << "Repeated line changed unexpectedly";

}

TEST_F(OrderTest, Merging)
{
    Drink coffee(2, "Капучино", 18000, true, 250, true);
    Order order(20, 3);
    order.addItem(salad, 1);
    order.addItem(coffee, 1);
    order.addItem(coffee, 2);
    order.addItem(salad, 2); // Повторная позиция не обязана быть последней.
    EXPECT_TRUE((order.getItems().size() == 2)) << "Identical items were not merged";
    EXPECT_TRUE((order.getItems()[0].getQuantity() == 3 && order.getItems()[1].getQuantity() == 3)) << "Merged quantity wrong";
    EXPECT_TRUE((order.getSubtotalKopecks() == 150000)) << "Merged subtotal wrong";

    salad.setPriceKopecks(35000);
    order.addItem(salad, 1);
    EXPECT_TRUE((order.getItems().size() == 3)) << "Different prices were merged";
    salad.rename("Другой салат");
    order.addItem(salad, 1);
    EXPECT_TRUE((order.getItems().size() == 4)) << "Different names were merged";
    salad.setWeightGrams(300);
    order.addItem(salad, 1);
    EXPECT_TRUE((order.getItems().size() == 5)) << "Different portions were merged";
    Dish other(3, salad.getName(), salad.getPriceKopecks(), true, salad.getWeightGrams());
    order.addItem(other, 1);
    EXPECT_TRUE((order.getItems().size() == 6)) << "Different source IDs were merged";
    coffee.setHot(false);
    order.addItem(coffee, 1);
    EXPECT_TRUE((order.getItems().size() == 7)) << "Hot and cold snapshots were merged";

    const auto maximumQuantity = std::numeric_limits<int>::max();
    Drink freeWater(4, "Вода", 0, true, 200, false);
    Order boundary(21, 1);
    boundary.addItem(freeWater, maximumQuantity - 1);
    boundary.addItem(freeWater, 1);
    expectException<std::overflow_error>([&] { boundary.addItem(freeWater, 1); });
    EXPECT_TRUE((boundary.getItems().size() == 1 && boundary.getItems()[0].getQuantity() == maximumQuantity)) << "Quantity overflow modified the order";
    const auto maximumMoney = std::numeric_limits<std::int64_t>::max();
    Dish expensive(5, "Набор", maximumMoney / 2 + 1, true, 100);
    Order moneyBoundary(22, 1);
    moneyBoundary.addItem(expensive, 1);
    expectException<std::overflow_error>([&] { moneyBoundary.addItem(expensive, 1); });
    EXPECT_TRUE((moneyBoundary.getItems().size() == 1 && moneyBoundary.getItems()[0].getQuantity() == 1)) << "Money overflow modified merged quantity";

    const auto first = OrderItem::restore(7, "Кофе", "250 мл", 18000, 1);
    const auto second = OrderItem::restore(8, "Суп", "300 г", 24550, 1);
    for (auto status : {OrderStatus::Created, OrderStatus::Preparing, OrderStatus::Ready, OrderStatus::Served, OrderStatus::Cancelled}) {
        auto restored = Order::restore(23, 3, 123, {first, second, first}, status, status == OrderStatus::Served);
        EXPECT_TRUE((restored.getItems().size() == 2 && restored.getItems()[0].getQuantity() == 2)) << "Legacy duplicate rows were not merged";
        EXPECT_TRUE((restored.getSubtotalKopecks() == 60550 && restored.getCreatedAtUnixSeconds() == 123
                && restored.getStatus() == status && restored.isPaid() == (status == OrderStatus::Served))) << "Legacy merge changed order metadata or total";
    }
    auto oldLimit = Order::restore(24, 1, 123,
        {OrderItem(freeWater, maximumQuantity), OrderItem(freeWater, 1)}, OrderStatus::Created, false);
    EXPECT_TRUE((oldLimit.getItems().size() == 2 && oldLimit.getSubtotalKopecks() == 0)) << "Valid legacy quantities were lost";

}

TEST_F(OrderTest, RejectedOperations)
{
    Drink unavailable(2, "Лимонад", 15000, false, 400, false);
    Order empty(4, 1);
    expectException<std::out_of_range>([&] { empty.changeQuantity(0, 1); });
    expectException<std::out_of_range>([&] { empty.removeItem(0); });
    expectException<std::invalid_argument>([&] { empty.addItem(unavailable, 1); });
    EXPECT_TRUE((empty.getItems().empty())) << "Rejected operation changed empty order";

    Order order(5, 2);
    order.addItem(salad, 2);
    for (int quantity : {0, -1, std::numeric_limits<int>::min()}) {
        expectException<std::invalid_argument>([&] { order.addItem(salad, quantity); });
        expectException<std::invalid_argument>([&] { order.changeQuantity(0, quantity); });
        EXPECT_TRUE((order.getItems().size() == 1)) << "Rejected quantity added a line";
        EXPECT_TRUE((order.getItems()[0].getQuantity() == 2)) << "Rejected quantity changed a line";
    }
    for (std::size_t index : {std::size_t{1}, std::numeric_limits<std::size_t>::max()}) {
        expectException<std::out_of_range>([&] { order.changeQuantity(index, 1); });
        expectException<std::out_of_range>([&] { order.removeItem(index); });
    }
    expectException<std::invalid_argument>([&] { order.addItem(unavailable, 1); });
    EXPECT_TRUE((order.getItems().size() == 1)) << "Rejected operation changed the line count";
    EXPECT_TRUE((order.getSubtotalKopecks() == 64000)) << "Rejected operation changed the subtotal";

    // Недоступность каталога запрещает новое добавление, но не портит снимок.
    salad.setAvailable(false);
    expectException<std::invalid_argument>([&] { order.addItem(salad, 1); });
    order.changeQuantity(0, 3);
    EXPECT_TRUE((order.getSubtotalKopecks() == 96000)) << "Existing snapshot depends on availability";

}

TEST_F(OrderTest, Overflow)
{
    const auto maximum = std::numeric_limits<std::int64_t>::max();
    Dish expensive(1, "Набор", maximum, true, 1000);
    Dish small(2, "Добавка", 1, true, 10);
    Drink freeWater(3, "Вода", 0, true, 200, false);
    Order order(6, 1);
    expectException<std::overflow_error>([&] { order.addItem(expensive, 2); });
    EXPECT_TRUE((order.getItems().empty())) << "Overflow added an invalid first line";
    order.addItem(expensive, 1);
    EXPECT_TRUE((order.getSubtotalKopecks() == maximum)) << "Maximum subtotal was rejected";
    expectException<std::overflow_error>([&] { order.addItem(small, 1); });
    expectException<std::overflow_error>([&] { order.changeQuantity(0, 2); });
    EXPECT_TRUE((order.getItems().size() == 1)) << "Overflow changed line count";
    EXPECT_TRUE((order.getItems()[0].getQuantity() == 1)) << "Overflow changed quantity";
    EXPECT_TRUE((order.getSubtotalKopecks() == maximum)) << "Overflow changed subtotal";
    order.addItem(freeWater, std::numeric_limits<int>::max());
    EXPECT_TRUE((order.getSubtotalKopecks() == maximum)) << "Zero-priced line caused overflow";

    // Каждая строка помещается в int64_t, но их общая сумма может не поместиться.
    Dish half(4, "Полнабора", maximum / 2, true, 500);
    Order sumOrder(7, 2);
    sumOrder.addItem(half, 1);
    sumOrder.addItem(small, 2);
    expectException<std::overflow_error>([&] { sumOrder.changeQuantity(0, 2); });
    EXPECT_TRUE((sumOrder.getItems()[0].getQuantity() == 1)) << "Sum overflow changed quantity";
    EXPECT_TRUE((sumOrder.getSubtotalKopecks() == maximum / 2 + 2)) << "Sum overflow changed subtotal";
    sumOrder.changeQuantity(1, 1);
    sumOrder.changeQuantity(0, 2);
    EXPECT_TRUE((sumOrder.getSubtotalKopecks() == maximum)) << "Exact sum boundary was rejected";
    sumOrder.removeItem(0);
    EXPECT_TRUE((sumOrder.getSubtotalKopecks() == 1)) << "Removal at boundary failed";

}

} // namespace
