/**
 * \file
 * \brief Неизменяемый извне снимок выданного и оплаченного заказа.
 *
 * \details Формирует текст, а выбор пути и запись файла выполняет интерфейс.
 */

#pragma once

#include "order.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * \brief Неизменяемый извне снимок выданного и оплаченного заказа.
 *
 * \details Создаётся для непустого выданного и оплаченного заказа. Хранит собственные копии данных. toText() формирует текст с временем в UTC, а запись файла выполняет интерфейс.
 * \version 0.1.0
 */
class Receipt
{
public:
    /**
     * \brief Копирует данные непустого выданного и оплаченного заказа; иначе бросает исключение.
     * \param[in] order Исходный непустой выданный и оплаченный заказ.
     * \throw std::logic_error Заказ не выдан, не оплачен, пуст либо имеет некорректное описание скидки.
     */
    explicit Receipt(const Order& order);

    /**
     * \brief Возвращает номер исходного заказа.
     * \return Идентификатор исходного заказа.
     */
    std::uint64_t getOrderId() const;
    /**
     * \brief Возвращает номер стола из снимка.
     * \return Номер обслуживаемого стола.
     */
    int getTableNumber() const;
    /**
     * \brief Возвращает сохранённое время создания заказа.
     * \return Время создания заказа в секундах Unix.
     */
    std::int64_t getCreatedAtUnixSeconds() const;
    /**
     * \brief Возвращает строки чека для чтения.
     * \return Ссылка на собственные строки объекта только для чтения.
     */
    const std::vector<OrderItem>& getItems() const;
    /**
     * \brief Возвращает сохранённую сумму до скидки.
     * \return Стоимость строки или сумма строк до скидки в целых копейках.
     */
    std::int64_t getSubtotalKopecks() const;
    /**
     * \brief Возвращает текст вида скидки и её параметра.
     * \return Ссылка на сохранённое текстовое описание скидки.
     */
    const std::string& getDiscountDescription() const;
    /**
     * \brief Возвращает фактически применённую скидку.
     * \return Фактически применяемый размер скидки в копейках.
     */
    std::int64_t getDiscountKopecks() const;
    /**
     * \brief Возвращает итоговую сумму чека.
     * \return Неотрицательная итоговая сумма в копейках.
     */
    std::int64_t getTotalKopecks() const;
    /**
     * \brief Возвращает сохранённое подтверждение оплаты.
     * \return true, если оплата уже отмечена.
     */
    bool isPaid() const;
    /**
     * \brief Формирует готовый текст чека с суммами и временем в UTC; файл не создаёт.
     * \return Текст чека с перечнем строк, суммами и временем в UTC.
     * \throw std::runtime_error Время заказа невозможно представить для форматирования.
     */
    std::string toText() const;

private:
    std::uint64_t orderId; ///< Номер заказа, для которого сформирован чек.
    int tableNumber; ///< Номер обслуженного стола.
    std::int64_t createdAtUnixSeconds; ///< Сохранённое время создания заказа, а не момент экспорта чека.
    std::vector<OrderItem> items; ///< Собственные копии строк: чек не зависит от дальнейшего времени жизни заказа.
    std::int64_t subtotalKopecks; ///< Сумма до скидки.
    std::string discountDescription; ///< Текстовое описание стратегии скидки.
    std::int64_t discountKopecks; ///< Фактическая сумма скидки.
    std::int64_t totalKopecks; ///< Итог к оплате в копейках.
    bool paid; ///< Снимок признака оплаты.
};
