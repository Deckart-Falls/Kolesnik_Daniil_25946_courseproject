/**
 * \file
 * \brief Блюдо: наследует общие свойства MenuItem и добавляет массу порции.
 */

#pragma once

#include "menuitem.h"

/**
 * \brief Блюдо: наследует общие свойства MenuItem и добавляет массу порции.
 *
 * \details Использует проверки общих полей из MenuItem. Масса относится к одной порции и должна быть положительной.
 * \version 0.1.0
 */
class Dish : public MenuItem
{
public:
    /**
     * \brief Передаёт общие параметры базовому классу и проверяет массу порции.
     * \param[in] id Идентификатор объекта. При создании должен быть положительным.
     * \param[in] name Название позиции, содержащее хотя бы один непробельный символ.
     * \param[in] priceKopecks Неотрицательная цена одной порции в целых копейках.
     * \param[in] available true, если позицию разрешено добавлять в заказ.
     * \param[in] weightGrams Положительная масса одной порции в граммах.
     * \throw std::invalid_argument Некорректные общие поля либо неположительная масса порции.
     */
    Dish(std::uint64_t id, std::string name,
         std::int64_t priceKopecks, bool available, int weightGrams);

    /**
     * \brief Возвращает массу одной порции в граммах.
     * \return Масса порции в граммах.
     */
    int getWeightGrams() const;
    /**
     * \brief Формирует описание порции для таблицы заказа и чека.
     * \return Текстовое описание порции.
     */
    std::string getPortionDescription() const override;
    /**
     * \brief Возвращает признак блюда без анализа текстового названия.
     * \return Элемент перечисления, обозначающий конкретный вид объекта.
     */
    MenuItemKind getKind() const override;

    /**
     * \brief Меняет массу; нулевая и отрицательная масса запрещены.
     * \param[in] newWeightGrams Новая положительная масса одной порции в граммах.
     * \throw std::invalid_argument Новая масса порции неположительна.
     */
    void setWeightGrams(int newWeightGrams);

private:
    int weightGrams; ///< Масса одной порции в граммах.
};
