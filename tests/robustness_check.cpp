#include <gtest/gtest.h>
#include "cafeservice.h"
#include "dish.h"
#include "drink.h"

#include <cstdlib>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>

// Контролируемый отказ выделения памяти в cafe-tests: включается только на время проверяемой операции.
namespace allocation {
long remaining = -1;
bool triggered = false;
void arm(long index) { remaining = index; triggered = false; }
void disarm() { remaining = -1; }
}
void* operator new(std::size_t size)
{
    if (allocation::remaining == 0) {
        allocation::remaining = -1;
        allocation::triggered = true;
        throw std::bad_alloc();
    }
    if (allocation::remaining > 0) --allocation::remaining;
    if (auto* result = std::malloc(size == 0 ? 1 : size)) return result;
    throw std::bad_alloc();
}
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

// Умышленно повреждаем поля для проверки защитного контракта CafeService.
// В обычной сборке CAFE_TEST_ACCESS не задан и такой доступ отсутствует.
struct OrderTestAccess {
    static void setId(Order& order, std::uint64_t id) { order.id = id; }
    static void setStatus(Order& order, OrderStatus status) { order.status = status; }
    static void setPaid(Order& order, bool paid) { order.paid = paid; }
};

namespace {

template<class Exception, class Operation> void expectFailure(Operation operation)
{
    EXPECT_THROW(operation(), Exception);
}

class DescribedDiscount : public Discount {
public:
    DescribedDiscount(DiscountKind kind, std::int64_t value) : kind(kind), value(value) {}
    std::int64_t calculateKopecks(std::int64_t) const override { return 0; }
    DiscountKind getKind() const override { return kind; }
    std::int64_t getValue() const override { return value; }
private:
    DiscountKind kind;
    std::int64_t value;
};

class RobustnessTest : public ::testing::Test
{
protected:
    void SetUp() override { allocation::disarm(); }
    void TearDown() override { allocation::disarm(); }
};

TEST_F(RobustnessTest, DefensiveImport)
{
    CafeService cafe;
    cafe.createDish("Сохранить прежнее меню", 100, true, 100);
    cafe.createOrder(3);
    auto reject = [&](auto damage) {
        Menu replacement;
        replacement.addItem(std::make_unique<Dish>(7, "Новое", 200, true, 200));
        std::vector<Order> orders;
        orders.emplace_back(8, 4);
        damage(orders.front());
        expectFailure<std::invalid_argument>([&] { cafe.replaceData(std::move(replacement), std::move(orders)); });
        EXPECT_TRUE((cafe.getMenu().getItems().size() == 1 && cafe.findMenuItem(1) && !cafe.findMenuItem(7))) << "Invalid import changed menu";
        EXPECT_TRUE((cafe.getOrders().size() == 1 && cafe.findOrder(1) && cafe.getNextOrderId() == 2)) << "Invalid import changed orders or counters";
    };
    reject([](Order& order) { OrderTestAccess::setId(order, 0); });
    reject([](Order& order) { OrderTestAccess::setPaid(order, true); });
    reject([](Order& order) { OrderTestAccess::setStatus(order, static_cast<OrderStatus>(999)); });
    const auto tooLarge = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) + 2;
    expectFailure<std::invalid_argument>([&] { cafe.replaceData(Menu{}, {}, tooLarge, 1); });
    expectFailure<std::invalid_argument>([&] { cafe.replaceData(Menu{}, {}, 1, tooLarge); });
    EXPECT_TRUE((cafe.findMenuItem(1) && cafe.findOrder(1))) << "Invalid saved counters replaced model";

}

TEST_F(RobustnessTest, ReceiptErrors)
{
    Dish dish(1, "Позиция", 105, true, 100);
    for (const auto& entry : {std::pair{DiscountKind::Percentage, std::int64_t{-1}},
                              std::pair{DiscountKind::Percentage, std::int64_t{101}},
                              std::pair{DiscountKind::Fixed, std::int64_t{-1}},
                              std::pair{static_cast<DiscountKind>(999), std::int64_t{0}}}) {
        Order order(1, 1);
        order.addItem(dish, 1);
        order.setDiscount(std::make_unique<DescribedDiscount>(entry.first, entry.second));
        order.startPreparing(); order.markReady(); order.markServed(); order.markPaid();
        expectFailure<std::logic_error>([&] { Receipt invalid(order); });
    }
    auto distant = Order::restore(2, 1, std::numeric_limits<std::int64_t>::max(),
                                  {OrderItem(dish, 1)}, OrderStatus::Served, true);
    Receipt distantReceipt(distant);
    expectFailure<std::runtime_error>([&] { distantReceipt.toText(); });

    auto paid = Order::restore(3, 1, 123, {OrderItem(dish, 1)}, OrderStatus::Served, true);
    Order moved(std::move(paid));
    expectFailure<std::logic_error>([&] { Receipt invalid(paid); });
    EXPECT_TRUE((Receipt(moved).getTotalKopecks() == 105)) << "Moving a paid order changed receipt";

}

TEST_F(RobustnessTest, AllocationFailures)
{
    const std::string longName(100, 'A');
    Drink drink(1, longName, 100, true, 300, true);
    int menuFailures = 0;
    for (long index = 0; index < 256; ++index) {
        Menu menu;
        menu.addItem(std::make_unique<Drink>(drink));
        allocation::arm(index);
        try {
            auto view = menu.getItems();
            allocation::disarm();
            EXPECT_TRUE((view.size() == 1 && view.front()->getName() == longName)) << "Menu view wrong after allocation failure";
        }
        catch (const std::bad_alloc&) { allocation::disarm(); ++menuFailures; }
        EXPECT_TRUE((menu.findById(1) && menu.getItems().size() == 1)) << "Failed menu view changed ownership";
        if (!allocation::triggered) break;
        EXPECT_TRUE((index < 255)) << "Menu allocation test did not terminate";
    }
    int orderFailures = 0;
    for (long index = 0; index < 256; ++index) {
        Order order(1, 1);
        order.addItem(drink, 1);
        allocation::arm(index);
        bool succeeded = false;
        try { order.addItem(drink, 1); allocation::disarm(); succeeded = true; }
        catch (const std::bad_alloc&) { allocation::disarm(); ++orderFailures; }
        EXPECT_TRUE((order.getItems().size() == 1 && order.getItems()[0].getQuantity() == (succeeded ? 2 : 1))) << "Failed merge partially changed order";
        EXPECT_TRUE((order.getSubtotalKopecks() == (succeeded ? 200 : 100))) << "Failed merge changed subtotal";
        if (!allocation::triggered) break;
        EXPECT_TRUE((index < 255)) << "Order allocation test did not terminate";
    }
    Drink expensive(2, longName, 123456789012345, true, 300, true);
    auto paid = Order::restore(1, 1, 123, {OrderItem(expensive, 2)}, OrderStatus::Served, true);
    Receipt receipt(paid);
    const auto expected = receipt.toText();
    int receiptFailures = 0;
    for (long index = 0; index < 512; ++index) {
        allocation::arm(index);
        try {
            const auto actual = receipt.toText();
            allocation::disarm();
            EXPECT_TRUE((actual == expected)) << "Receipt silently returned partial text after allocation failure";
        }
        catch (const std::bad_alloc&) { allocation::disarm(); ++receiptFailures; }
        catch (const std::ios_base::failure&) { allocation::disarm(); ++receiptFailures; }
        EXPECT_TRUE((receipt.getTotalKopecks() == 246913578024690 && receipt.getItems().size() == 1)) << "Failed text formatting changed receipt";
        if (!allocation::triggered) break;
        EXPECT_TRUE((index < 511)) << "Receipt allocation test did not terminate";
    }
    EXPECT_TRUE((menuFailures > 0 && orderFailures > 0 && receiptFailures > 0)) << "Allocation failures were not exercised";

}
} // namespace
