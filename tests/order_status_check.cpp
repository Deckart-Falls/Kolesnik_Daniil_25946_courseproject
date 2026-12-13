#include <gtest/gtest.h>
#include "dish.h"
#include "drink.h"
#include "fixeddiscount.h"
#include "order.h"
#include "percentagediscount.h"

#include <array>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

// Снимок всех данных позволяет проверить отсутствие побочных изменений при отказе.
std::string snapshot(const Order& order)
{
    std::ostringstream result;
    result << order.getId() << ' ' << order.getTableNumber() << ' '
           << order.getCreatedAtUnixSeconds() << ' ' << static_cast<int>(order.getStatus())
           << ' ' << order.isPaid() << ' ' << order.getSubtotalKopecks()
           << ' ' << order.getDiscountKopecks() << ' ' << order.getTotalKopecks()
           << ' ' << order.getDiscount();
    for (const auto& line : order.getItems()) {
        result << '\n' << line.getMenuItemId() << ' ' << line.getName() << ' '
               << line.getPortionDescription() << ' ' << line.getUnitPriceKopecks()
               << ' ' << line.getQuantity() << ' ' << line.getSubtotalKopecks();
    }
    return result.str();
}

template<class Operation>
void expectRejected(Order& order, Operation operation)
{
    const auto before = snapshot(order);
    EXPECT_THROW(operation(), std::logic_error);
    EXPECT_EQ(snapshot(order), before) << "Rejected operation changed the order";
}

Order makeOrder(OrderStatus state, bool paid = false)
{
    Dish dish(1, "Набор", 50000, true, 500);
    Order order(1, 3);
    order.addItem(dish, 1);
    order.setDiscount(std::make_unique<PercentageDiscount>(10));
    if (state == OrderStatus::Cancelled) {
        order.cancel();
        return order;
    }
    if (state != OrderStatus::Created) order.startPreparing();
    if (state == OrderStatus::Ready || state == OrderStatus::Served) order.markReady();
    if (state == OrderStatus::Served) order.markServed();
    if (paid) order.markPaid();
    return order;
}

TEST(OrderStatusTest, Lifecycle)
{
    Dish dish(1, "Набор", 50000, true, 500);
    Order order(7, 3);
    EXPECT_TRUE((order.getStatus() == OrderStatus::Created && !order.isPaid())) << "Initial state";
    order.addItem(dish, 1);
    order.setDiscount(std::make_unique<PercentageDiscount>(10));
    const auto createdAt = order.getCreatedAtUnixSeconds();
    order.startPreparing();
    EXPECT_TRUE((order.getStatus() == OrderStatus::Preparing && !order.isPaid())) << "Preparing state";

    dish.rename("Другой набор");
    dish.setPriceKopecks(90000);
    dish.setAvailable(false);
    EXPECT_TRUE((order.getTotalKopecks() == 45000)) << "Catalog changed a preparing order";
    order.markReady();
    EXPECT_TRUE((order.getStatus() == OrderStatus::Ready && !order.isPaid())) << "Ready state";
    order.markServed();
    EXPECT_TRUE((order.getStatus() == OrderStatus::Served && !order.isPaid())) << "Served state";
    order.markPaid();
    EXPECT_TRUE((order.getStatus() == OrderStatus::Served && order.isPaid())) << "Payment must be separate from status";
    EXPECT_TRUE((order.getId() == 7 && order.getTableNumber() == 3 &&
            order.getCreatedAtUnixSeconds() == createdAt)) << "Lifecycle changed identity or creation time";
    EXPECT_TRUE((order.getSubtotalKopecks() == 50000 && order.getDiscountKopecks() == 5000 &&
            order.getTotalKopecks() == 45000)) << "Lifecycle changed the amounts";
    expectRejected(order, [&] { order.markPaid(); });

}

enum class Action { Add, Change, Remove, SetDiscount, ClearDiscount, Start, Ready, Serve, Cancel, Pay };

void perform(Order& order, Action action)
{
    Dish dish(2, "Салат", 32000, true, 250);
    switch (action) {
    case Action::Add: order.addItem(dish, 1); break;
    case Action::Change: order.changeQuantity(0, 3); break;
    case Action::Remove: order.removeItem(0); break;
    case Action::SetDiscount: order.setDiscount(std::make_unique<FixedDiscount>(7000)); break;
    case Action::ClearDiscount: order.clearDiscount(); break;
    case Action::Start: order.startPreparing(); break;
    case Action::Ready: order.markReady(); break;
    case Action::Serve: order.markServed(); break;
    case Action::Cancel: order.cancel(); break;
    case Action::Pay: order.markPaid(); break;
    }
}

TEST(OrderStatusTest, OperationMatrix)
{
    struct StateCase {
        OrderStatus state;
        bool paid;
        std::array<bool, 10> allowed;
    };
    // Столбцы: add, change, remove, setDiscount, clearDiscount, start, ready, serve, cancel, pay.
    const std::array<StateCase, 6> cases{{
        {OrderStatus::Created, false,   {true, true, true, true, true, true, false, false, true, false}},
        {OrderStatus::Preparing, false, {false, false, false, false, false, false, true, false, false, false}},
        {OrderStatus::Ready, false,     {false, false, false, false, false, false, false, true, false, false}},
        {OrderStatus::Served, false,    {false, false, false, false, false, false, false, false, false, true}},
        {OrderStatus::Cancelled, false, {false, false, false, false, false, false, false, false, false, false}},
        {OrderStatus::Served, true,     {false, false, false, false, false, false, false, false, false, false}}
    }};
    for (const auto& testCase : cases) {
        for (std::size_t index = 0; index < testCase.allowed.size(); ++index) {
            auto order = makeOrder(testCase.state, testCase.paid);
            const auto action = static_cast<Action>(index);
            if (testCase.allowed[index]) {
                perform(order, action);
            }
            else {
                expectRejected(order, [&] { perform(order, action); });
            }
        }
    }

}

TEST(OrderStatusTest, EmptyAndCancelled)
{
    Order empty(2, 1);
    expectRejected(empty, [&] { empty.startPreparing(); });
    expectRejected(empty, [&] { empty.markReady(); });
    expectRejected(empty, [&] { empty.markServed(); });
    expectRejected(empty, [&] { empty.markPaid(); });
    empty.cancel();
    EXPECT_TRUE((empty.getStatus() == OrderStatus::Cancelled && !empty.isPaid())) << "Empty order cancellation";
    EXPECT_TRUE((empty.getItems().empty())) << "Cancellation added a line";
    expectRejected(empty, [&] { empty.cancel(); });

    auto cancelled = makeOrder(OrderStatus::Cancelled);
    EXPECT_TRUE((!cancelled.isPaid() && cancelled.getItems().size() == 1)) << "Cancellation lost history";
    EXPECT_TRUE((cancelled.getTotalKopecks() == 45000 && cancelled.getDiscount() != nullptr)) << "Cancellation lost amounts or discount";
    expectRejected(cancelled, [&] { cancelled.setDiscount(nullptr); });

}

TEST(OrderStatusTest, ZeroTotalAndNullDiscount)
{
    Dish dish(3, "Блюдо", 5000, true, 200);
    Order zero(3, 1);
    zero.addItem(dish, 1);
    zero.setDiscount(std::make_unique<PercentageDiscount>(100));
    zero.startPreparing();
    EXPECT_TRUE((zero.getTotalKopecks() == 0)) << "Zero total changed";
    expectRejected(zero, [&] { zero.setDiscount(nullptr); });
    zero.markReady();
    zero.markServed();
    zero.markPaid();
    EXPECT_TRUE((zero.isPaid())) << "Zero-total order cannot be completed";

    Order noDiscount(4, 2);
    noDiscount.addItem(dish, 1);
    noDiscount.startPreparing();
    expectRejected(noDiscount, [&] { noDiscount.clearDiscount(); });
    EXPECT_TRUE((noDiscount.getDiscount() == nullptr && noDiscount.getTotalKopecks() == 5000)) << "Order without discount changed";

}

class TestDiscount final : public Discount
{
public:
    explicit TestDiscount(const bool& valid) : valid(valid) {}
    std::int64_t calculateKopecks(std::int64_t) const override { return valid ? 0 : -1; }
    DiscountKind getKind() const override { return DiscountKind::Fixed; }
    std::int64_t getValue() const override { return 0; }
private:
    const bool& valid;
};

TEST(OrderStatusTest, FailedStartAndIndependentOrders)
{
    bool valid = true;
    Dish dish(4, "Блюдо", 10000, true, 200);
    Order order(5, 1);
    order.addItem(dish, 1);
    order.setDiscount(std::make_unique<TestDiscount>(valid));
    valid = false;
    bool rejected = false;
    try { order.startPreparing(); }
    catch (const std::logic_error&) { rejected = true; }
    EXPECT_TRUE((rejected && order.getStatus() == OrderStatus::Created && !order.isPaid())) << "Failed calculation changed the state";
    valid = true;
    order.startPreparing();

    Order other(6, 2);
    other.addItem(dish, 1);
    EXPECT_TRUE((other.getStatus() == OrderStatus::Created && !other.isPaid())) << "Orders share state";
    other.cancel();
    EXPECT_TRUE((order.getStatus() == OrderStatus::Preparing)) << "Cancelling another order changed state";

}

} // namespace
