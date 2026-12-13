/**
 * @file
 * @brief Реализация класса PercentageDiscount. Стратегия процентной скидки с целочисленным округлением до копейки.
 */

#include "percentagediscount.h"

#include <stdexcept>

// Принимает целый процент от 0 до 100 включительно.
PercentageDiscount::PercentageDiscount(int discountPercent)
    : percent(discountPercent)
{
    if (percent < 0 || percent > 100) {
        throw std::invalid_argument("Процент скидки должен быть от 0 до 100");
    }
}

// Рассчитывает процент от суммы без переполнения; половина копейки округляется вверх.
std::int64_t PercentageDiscount::calculateKopecks(std::int64_t subtotalKopecks) const
{
    if (subtotalKopecks < 0) {
        throw std::invalid_argument("Сумма до скидки не может быть отрицательной");
    }

    // Разделение на частное и остаток защищает от переполнения subtotal * percent.
    // Прибавление 50 перед делением на 100 округляет половину копейки вверх.
    const auto whole = (subtotalKopecks / 100) * percent;
    const auto remainder = ((subtotalKopecks % 100) * percent + 50) / 100;
    return whole + remainder;
}

// Возвращает вид процентной скидки.
DiscountKind PercentageDiscount::getKind() const
{
    return DiscountKind::Percentage;
}

// Возвращает процент, который следует сохранять и отображать.
std::int64_t PercentageDiscount::getValue() const
{
    return percent;
}
