/**
 * \file
 * \brief Напиток: наследует MenuItem и хранит объём и способ подачи.
 */

#pragma once

#include "menuitem.h"

/**
 * \brief Напиток: наследует MenuItem и хранит объём и способ подачи.
 *
 * \details Объём задаётся для одной порции. Признак hot отличает горячую подачу от холодной и входит в текстовое описание порции.
 * \version 0.1.0
 */
class Drink : public MenuItem
{
public:
    /**
     * \brief Создаёт общую часть позиции, проверяет объём и запоминает способ подачи.
     * \param[in] id Идентификатор объекта. При создании должен быть положительным.
     * \param[in] name Название позиции, содержащее хотя бы один непробельный символ.
     * \param[in] priceKopecks Неотрицательная цена одной порции в целых копейках.
     * \param[in] available true, если позицию разрешено добавлять в заказ.
     * \param[in] volumeMl Положительный объём одной порции в миллилитрах.
     * \param[in] hot true для горячей подачи и false для холодной.
     * \throw std::invalid_argument Некорректные общие поля либо неположительный объём порции.
     */
    Drink(std::uint64_t id, std::string name,
          std::int64_t priceKopecks, bool available, int volumeMl, bool hot);

    /**
     * \brief Возвращает объём одной порции в миллилитрах.
     * \return Объём порции в миллилитрах.
     */
    int getVolumeMl() const;
    /**
     * \brief Возвращает true для горячей подачи и false для холодной.
     * \return true для горячей подачи.
     */
    bool isHot() const;
    /**
     * \brief Формирует текст с объёмом и способом подачи.
     * \return Текстовое описание порции.
     */
    std::string getPortionDescription() const override;
    /**
     * \brief Возвращает признак напитка.
     * \return Элемент перечисления, обозначающий конкретный вид объекта.
     */
    MenuItemKind getKind() const override;

    /**
     * \brief Меняет объём после проверки положительного значения.
     * \param[in] newVolumeMl Новый положительный объём одной порции в миллилитрах.
     * \throw std::invalid_argument Новый объём порции неположителен.
     */
    void setVolumeMl(int newVolumeMl);
    /**
     * \brief Меняет признак горячей подачи.
     * \param[in] newHot Новый признак горячей подачи.
     */
    void setHot(bool newHot);

private:
    int volumeMl; ///< Объём одной порции в миллилитрах.
    bool hot; ///< Признак горячей подачи.
};
