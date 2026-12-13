/**
 * \file
 * \brief Одна строка заказа со снимком данных позиции на момент добавления.
 *
 * \details Изменение или удаление исходной позиции меню не меняет этот снимок.
 */

#pragma once

#include "menuitem.h"

#include <cstdint>
#include <string>

/**
 * \brief Одна строка заказа со снимком данных позиции на момент добавления.
 *
 * \details Сохраняет ID, название, описание порции, цену единицы и количество. Изменение или удаление исходной позиции меню не меняет историческую строку.
 * \version 0.1.0
 */
class OrderItem
{
public:
    /**
     * \brief Создаёт и проверяет снимок позиции и количество.
     * \param[in] item Исходная позиция меню, данные которой копируются в строку.
     * \param[in] quantity Положительное количество единиц позиции.
     * \throw std::invalid_argument Некорректные данные снимка или неположительное количество.
     * \throw std::overflow_error Произведение цены и количества не помещается в int64_t.
     */
    OrderItem(const MenuItem& item, int quantity);
    /**
     * \brief Восстанавливает историческую строку из базы без обращения к текущему меню.
     * \param[in] menuItemId ID исходной позиции меню, сохранённый в строке заказа.
     * \param[in] name Название позиции, содержащее хотя бы один непробельный символ.
     * \param[in] portionDescription Непустое текстовое описание порции на момент добавления.
     * \param[in] unitPriceKopecks Сохранённая неотрицательная цена единицы в копейках.
     * \param[in] quantity Положительное количество единиц позиции.
     * \return Проверенный объект OrderItem, восстановленный из сохранённых данных.
     * \throw std::invalid_argument Некорректные данные снимка или неположительное количество.
     * \throw std::overflow_error Произведение цены и количества не помещается в int64_t.
     */
    static OrderItem restore(std::uint64_t menuItemId, std::string name,
                             std::string portionDescription, std::int64_t unitPriceKopecks,
                             int quantity);

    /**
     * \brief Возвращает ID исходной позиции, даже если она уже удалена из меню.
     * \return Исторический ID исходной позиции меню.
     */
    std::uint64_t getMenuItemId() const;
    /**
     * \brief Возвращает сохранённое название.
     * \return Копия сохранённого названия.
     */
    std::string getName() const;
    /**
     * \brief Возвращает сохранённое описание порции.
     * \return Текстовое описание порции.
     */
    std::string getPortionDescription() const;
    /**
     * \brief Возвращает цену одной единицы на момент добавления.
     * \return Сохранённая цена единицы в копейках.
     */
    std::int64_t getUnitPriceKopecks() const;
    /**
     * \brief Возвращает положительное количество единиц.
     * \return Количество единиц в строке.
     */
    int getQuantity() const;
    /**
     * \brief Вычисляет стоимость строки: цена единицы умножается на количество.
     * \return Стоимость строки или сумма строк до скидки в целых копейках.
     */
    std::int64_t getSubtotalKopecks() const;

    /**
     * \brief Проверяет положительность количества и переполнение стоимости до изменения поля.
     * \param[in] newQuantity Новое положительное количество, не вызывающее переполнения суммы.
     * \throw std::invalid_argument Новое количество неположительно.
     * \throw std::overflow_error Произведение цены и количества не помещается в int64_t.
     */
    void setQuantity(int newQuantity);

private:
    /**
     * \brief Создаёт и проверяет снимок позиции и количество.
     * \param[in] menuItemId ID исходной позиции меню, сохранённый в строке заказа.
     * \param[in] name Название позиции, содержащее хотя бы один непробельный символ.
     * \param[in] portionDescription Непустое текстовое описание порции на момент добавления.
     * \param[in] unitPriceKopecks Сохранённая неотрицательная цена единицы в копейках.
     * \param[in] quantity Положительное количество единиц позиции.
     * \throw std::invalid_argument Некорректные данные снимка или неположительное количество.
     * \throw std::overflow_error Произведение цены и количества не помещается в int64_t.
     */
    OrderItem(std::uint64_t menuItemId, std::string name, std::string portionDescription,
              std::int64_t unitPriceKopecks, int quantity);
    std::uint64_t menuItemId; ///< ID позиции в истории; объект MenuItem для чтения этой строки уже не нужен.
    std::string name; ///< Снимок названия.
    std::string portionDescription; ///< Снимок массы, объёма и способа подачи в текстовом виде.
    std::int64_t unitPriceKopecks; ///< Снимок цены одной единицы в копейках.
    int quantity; ///< Количество единиц в данной строке.
};
