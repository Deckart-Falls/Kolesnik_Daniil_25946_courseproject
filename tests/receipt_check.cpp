#include <gtest/gtest.h>
#include "dish.h"
#include "drink.h"
#include "fixeddiscount.h"
#include "percentagediscount.h"
#include "receipt.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace {

template<class Operation>
void expectRejected(Operation operation)
{
    EXPECT_THROW(operation(), std::logic_error);
}

void finish(Order& order)
{
    order.startPreparing();
    order.markReady();
    order.markServed();
    order.markPaid();
}

TEST(ReceiptTest, SnapshotAndText)
{
    static_assert(std::is_same_v<decltype(std::declval<Receipt&>().getItems()),
                                const std::vector<OrderItem>&>);
    Dish dish(1, "Цезарь", 32000, true, 250);
    Drink drink(2, "Чай", 15050, true, 300, true);
    Order order(7, 3);
    order.addItem(dish, 2);
    order.addItem(drink, 1);
    order.setDiscount(std::make_unique<PercentageDiscount>(10));
    finish(order);
    const Receipt receipt(order);
    EXPECT_TRUE((receipt.getOrderId() == 7 && receipt.getTableNumber() == 3)) << "Receipt identity";
    EXPECT_TRUE((receipt.getCreatedAtUnixSeconds() == order.getCreatedAtUnixSeconds())) << "Receipt time";
    EXPECT_TRUE((receipt.getItems().size() == 2 && receipt.isPaid())) << "Receipt lines or payment";
    EXPECT_TRUE((receipt.getSubtotalKopecks() == 79050 && receipt.getDiscountKopecks() == 7905 &&
            receipt.getTotalKopecks() == 71145)) << "Receipt amounts";
    EXPECT_TRUE((receipt.getDiscountDescription() == "10%")) << "Percentage description";
    const auto text = receipt.toText();
    for (const auto* expected : {"Заказ № 7", "Столик: 3", " UTC", "Цезарь (250 г)",
                                "Чай (300 мл, горячий)", "2 x 320,00 руб. = 640,00 руб.",
                                "150,50 руб.", "Сумма без скидки: 790,50 руб.",
                                "Скидка (10%): 79,05 руб.", "Итого: 711,45 руб.", "Оплата: оплачено"}) {
        EXPECT_TRUE((text.find(expected) != std::string::npos)) << "Receipt text is incomplete";
    }
    dish.rename("Другой салат");
    dish.setPriceKopecks(1);
    drink.setVolumeMl(400);
    order = Order(99, 1); // Уничтожаем исходные строки и стратегию.
    EXPECT_TRUE((receipt.toText() == text)) << "Receipt depends on the source order or menu";

}

TEST(ReceiptTest, Restrictions)
{
    Dish dish(1, "Блюдо", 5000, true, 200);
    Order order(1, 1);
    expectRejected([&] { Receipt invalid(order); });
    order.addItem(dish, 1);
    expectRejected([&] { Receipt invalid(order); });
    order.startPreparing();
    expectRejected([&] { Receipt invalid(order); });
    order.markReady();
    expectRejected([&] { Receipt invalid(order); });
    order.markServed();
    expectRejected([&] { Receipt invalid(order); });
    order.markPaid();
    EXPECT_TRUE((Receipt(order).isPaid())) << "Paid order rejected";
    Order cancelled(2, 1);
    cancelled.addItem(dish, 1);
    cancelled.cancel();
    expectRejected([&] { Receipt invalid(cancelled); });

}

TEST(ReceiptTest, DiscountsAndBoundaries)
{
    Dish dish(1, "Блюдо", 5000, true, 200);
    Order fixed(1, 1);
    fixed.addItem(dish, 1);
    fixed.setDiscount(std::make_unique<FixedDiscount>(7000));
    finish(fixed);
    const Receipt free(fixed);
    EXPECT_TRUE((free.getDiscountDescription() == "70,00 руб." && free.getDiscountKopecks() == 5000 &&
            free.getTotalKopecks() == 0)) << "Fixed discount receipt";
    EXPECT_TRUE((free.toText().find("Итого: 0,00 руб.") != std::string::npos)) << "Zero total format";

    const Receipt detached = [&] {
        Order local(2, 1);
        local.addItem(dish, 1);
        finish(local);
        return Receipt(local);
    }();
    EXPECT_TRUE((detached.getDiscountDescription() == "Нет" && detached.getDiscountKopecks() == 0 &&
            detached.getTotalKopecks() == 5000)) << "Receipt without discount";
    EXPECT_TRUE((detached.toText().find("Скидка (Нет): 0,00 руб.") != std::string::npos)) << "No-discount text";

    const auto maximum = std::numeric_limits<std::int64_t>::max();
    Dish expensive(3, "Набор", maximum, true, 1000);
    Order large(3, 1);
    large.addItem(expensive, 1);
    finish(large);
    const Receipt boundary(large);
    EXPECT_TRUE((boundary.getTotalKopecks() == maximum)) << "Receipt boundary amount";
    EXPECT_TRUE((boundary.toText().find("92233720368547758,07 руб.") != std::string::npos)) << "Receipt boundary format";

}

} // namespace
