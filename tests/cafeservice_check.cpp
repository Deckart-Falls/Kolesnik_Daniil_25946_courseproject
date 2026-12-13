#include <gtest/gtest.h>
#include "cafeservice.h"
#include "dish.h"
#include "drink.h"
#include "percentagediscount.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

template<class Exception, class Operation>
void expectException(Operation operation)
{
    EXPECT_THROW(operation(), Exception);
}

void finish(Order& order)
{
    order.startPreparing();
    order.markReady();
    order.markServed();
    order.markPaid();
}

TEST(CafeServiceTest, CatalogOrdersAndReceipt)
{
    CafeService cafe;
    const CafeService& view = cafe;
    EXPECT_TRUE((view.getMenu().getItems().empty() && view.getOrders().empty())) << "New cafe is not empty";
    EXPECT_TRUE((cafe.findMenuItem(1) == nullptr && view.findMenuItem(1) == nullptr &&
            cafe.findOrder(1) == nullptr && view.findOrder(1) == nullptr)) << "Empty lookup";
    const auto salad = cafe.createDish("Салат", 32000, true, 250);
    const auto tea = cafe.createDrink("Чай", 15000, true, 300, true);
    EXPECT_TRUE((salad == 1 && tea == 2)) << "Catalog IDs must be shared between kinds";
    EXPECT_TRUE((view.findMenuItem(salad)->getKind() == MenuItemKind::Dish &&
            view.findMenuItem(tea)->getKind() == MenuItemKind::Drink)) << "Catalog kinds";
    const auto first = cafe.createOrder(3);
    const auto second = cafe.createOrder(4);
    EXPECT_TRUE((first != second && view.getOrders().size() == 2)) << "Order IDs";
    cafe.addItemToOrder(first, salad, 2);
    cafe.addItemToOrder(first, tea, 1);
    EXPECT_TRUE((view.findOrder(first)->getSubtotalKopecks() == 79000 &&
            view.findOrder(second)->getItems().empty())) << "Orders are not independent";
    expectException<std::logic_error>([&] { cafe.createReceipt(first); });
    auto* order = cafe.findOrder(first);
    order->setDiscount(std::make_unique<PercentageDiscount>(10));
    finish(*order);
    const auto receipt = view.createReceipt(first);
    const auto text = receipt.toText();
    EXPECT_TRUE((receipt.getTotalKopecks() == 71100)) << "Service receipt total";
    cafe.findMenuItem(salad)->rename("Изменённый салат");
    cafe.removeMenuItem(salad);
    EXPECT_TRUE((cafe.findMenuItem(salad) == nullptr && receipt.toText() == text)) << "Removal changed history";
    EXPECT_TRUE((view.findOrder(first)->getItems()[0].getName() == "Салат")) << "Order snapshot changed";
    const auto next = cafe.createDish("Суп", 25000, true, 300);
    EXPECT_TRUE((next == 3)) << "Deleted catalog ID was reused";

}

TEST(CafeServiceTest, Errors)
{
    CafeService cafe;
    expectException<std::invalid_argument>([&] { cafe.createDish("", 100, true, 200); });
    expectException<std::invalid_argument>([&] { cafe.createDrink("Чай", -1, true, 300, true); });
    expectException<std::invalid_argument>([&] { cafe.createOrder(0); });
    const auto item = cafe.createDrink("Чай", 15000, false, 300, true);
    const auto orderId = cafe.createOrder(3);
    EXPECT_TRUE((item == 1 && orderId == 1)) << "Failed creation consumed an ID";
    expectException<std::out_of_range>([&] { cafe.addItemToOrder(999, item, 1); });
    expectException<std::out_of_range>([&] { cafe.addItemToOrder(orderId, 999, 1); });
    expectException<std::out_of_range>([&] { cafe.removeMenuItem(999); });
    expectException<std::out_of_range>([&] { cafe.createReceipt(999); });
    expectException<std::invalid_argument>([&] { cafe.addItemToOrder(orderId, item, 1); });
    cafe.findMenuItem(item)->setAvailable(true);
    expectException<std::invalid_argument>([&] { cafe.addItemToOrder(orderId, item, 0); });
    EXPECT_TRUE((cafe.findOrder(orderId)->getItems().empty())) << "Rejected add changed order";
    cafe.addItemToOrder(orderId, item, 1);
    cafe.findOrder(orderId)->startPreparing();
    expectException<std::logic_error>([&] { cafe.addItemToOrder(orderId, item, 1); });

}

TEST(CafeServiceTest, Replacement)
{
    CafeService cafe;
    cafe.createDish("Старое меню", 100, true, 100);
    cafe.createOrder(1);
    Menu loaded;
    loaded.addItem(std::make_unique<Dish>(40, "Суп", 25000, true, 300));
    loaded.addItem(std::make_unique<Drink>(80, "Чай", 15000, true, 300, true));
    std::vector<Order> history;
    history.emplace_back(50, 3);
    Dish historical(99, "Историческое блюдо", 32000, true, 250);
    history[0].addItem(historical, 1);
    finish(history[0]);
    history.emplace_back(60, 4);
    history[1].cancel();
    history.emplace_back(51, 5);
    history.emplace_back(52, 6);
    history.back().addItem(historical, 1);
    history.back().startPreparing();
    history.emplace_back(53, 7);
    history.back().addItem(historical, 1);
    history.back().startPreparing();
    history.back().markReady();
    cafe.replaceData(std::move(loaded), std::move(history));
    EXPECT_TRUE((cafe.findMenuItem(1) == nullptr && cafe.findOrder(1) == nullptr)) << "Old model remained";
    EXPECT_TRUE((cafe.getMenu().getItems().size() == 2 && cafe.getOrders().size() == 5)) << "Replacement counts";
    EXPECT_TRUE((cafe.findOrder(51)->getStatus() == OrderStatus::Created &&
            cafe.findOrder(52)->getStatus() == OrderStatus::Preparing &&
            cafe.findOrder(53)->getStatus() == OrderStatus::Ready)) << "Imported states changed";
    EXPECT_TRUE((cafe.createReceipt(50).getTotalKopecks() == 32000)) << "Historical product missing from catalog broke receipt";
    EXPECT_TRUE((cafe.createDish("Новое блюдо", 10000, true, 200) == 100)) << "Catalog ID must also exceed historical product IDs";
    EXPECT_TRUE((cafe.createOrder(5) == 61)) << "Order ID after replacement";

    std::vector<Order> duplicate;
    duplicate.emplace_back(8, 1);
    duplicate.emplace_back(8, 2);
    expectException<std::invalid_argument>([&] { cafe.replaceData(Menu{}, std::move(duplicate)); });
    EXPECT_TRUE((cafe.findMenuItem(80) != nullptr && cafe.findOrder(50) != nullptr &&
            cafe.getOrders().size() == 6)) << "Failed replacement changed current data";
    EXPECT_TRUE((cafe.createOrder(6) == 62)) << "Failed replacement changed the counter";

    std::vector<Order> invalid;
    invalid.emplace_back(9, 1);
    invalid[0].addItem(historical, 1);
    invalid[0].startPreparing();
    Order detached(std::move(invalid[0])); // В исходном заказе остался Preparing без строк.
    expectException<std::invalid_argument>([&] { cafe.replaceData(Menu{}, std::move(invalid)); });
    EXPECT_TRUE((cafe.findOrder(50) != nullptr)) << "Rejected inconsistent order replaced data";

    cafe.replaceData(Menu{}, {});
    EXPECT_TRUE((cafe.getMenu().getItems().empty() && cafe.getOrders().empty())) << "Empty replacement";
    EXPECT_TRUE((cafe.createOrder(1) == 1)) << "Empty replacement did not reset counter";

}

TEST(CafeServiceTest, IdLimits)
{
    const auto maximum = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    CafeService cafe;
    Menu loaded;
    loaded.addItem(std::make_unique<Dish>(maximum - 1, "Блюдо", 100, true, 100));
    std::vector<Order> orders;
    orders.emplace_back(maximum - 1, 1);
    cafe.replaceData(std::move(loaded), std::move(orders));
    EXPECT_TRUE((cafe.createDrink("Чай", 100, true, 200, true) == maximum)) << "Last catalog ID";
    EXPECT_TRUE((cafe.createOrder(1) == maximum)) << "Last order ID";
    expectException<std::overflow_error>([&] { cafe.createDish("Суп", 100, true, 100); });
    expectException<std::overflow_error>([&] { cafe.createDrink("Вода", 0, true, 200, false); });
    expectException<std::overflow_error>([&] { cafe.createOrder(1); });
    EXPECT_TRUE((cafe.getMenu().getItems().size() == 2 && cafe.getOrders().size() == 2)) << "Overflow changed data";

    Menu tooLarge;
    tooLarge.addItem(std::make_unique<Dish>(maximum + 1, "Блюдо", 100, true, 100));
    expectException<std::invalid_argument>([&] { cafe.replaceData(std::move(tooLarge), {}); });
    std::vector<Order> tooLargeOrders;
    tooLargeOrders.emplace_back(maximum + 1, 1);
    expectException<std::invalid_argument>([&] { cafe.replaceData(Menu{}, std::move(tooLargeOrders)); });
    Dish largeSource(maximum + 1, "Историческая позиция", 100, true, 100);
    std::vector<Order> invalidLines;
    invalidLines.emplace_back(1, 1);
    invalidLines[0].addItem(largeSource, 1);
    expectException<std::invalid_argument>([&] { cafe.replaceData(Menu{}, std::move(invalidLines)); });
    EXPECT_TRUE((cafe.findOrder(maximum) != nullptr)) << "Rejected out-of-range import replaced data";

}

} // namespace
