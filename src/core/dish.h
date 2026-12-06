#pragma once

#include "menuitem.h"

class Dish : public MenuItem
{
public:
    Dish(std::uint64_t id, std::string name,
         std::int64_t priceKopecks, bool available, int weightGrams);

    int getWeightGrams() const;
    std::string getPortionDescription() const override;
    MenuItemKind getKind() const override;

    void setWeightGrams(int newWeightGrams);

private:
    int weightGrams;
};
