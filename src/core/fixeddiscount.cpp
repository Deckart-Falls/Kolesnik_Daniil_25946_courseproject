/**
 * @file
 * @brief Реализация класса FixedDiscount. Стратегия скидки на заданную сумму с ограничением стоимостью заказа.
 */

#include "fixeddiscount.h"

#include <algorithm>
#include <stdexcept>

// Принимает неотрицательную сумму скидки в копейках.
FixedDiscount::FixedDiscount(std::int64_t discountAmountKopecks)
    : amountKopecks(discountAmountKopecks)
{
    if (amountKopecks < 0) {
        throw std::invalid_argument("Фиксированная скидка не может быть отрицательной");
    }
}

// Возвращает меньшую из сумм: заданную скидку или стоимость заказа.
std::int64_t FixedDiscount::calculateKopecks(std::int64_t subtotalKopecks) const
{
    if (subtotalKopecks < 0) {
        throw std::invalid_argument("Сумма до скидки не может быть отрицательной");
    }
    return std::min(amountKopecks, subtotalKopecks);
}

// Возвращает вид фиксированной скидки.
DiscountKind FixedDiscount::getKind() const
{
    return DiscountKind::Fixed;
}

// Возвращает заданную сумму скидки в копейках, даже если фактически применена меньшая.
std::int64_t FixedDiscount::getValue() const
{
    return amountKopecks;
}
