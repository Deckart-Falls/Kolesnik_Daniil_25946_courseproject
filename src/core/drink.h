#pragma once

#include "menuitem.h"

class Drink : public MenuItem
{
public:
    Drink(std::uint64_t id, std::string name,
          std::int64_t priceKopecks, bool available, int volumeMl, bool hot);

    int getVolumeMl() const;
    bool isHot() const;
    std::string getPortionDescription() const override;
    MenuItemKind getKind() const override;

    void setVolumeMl(int newVolumeMl);
    void setHot(bool newHot);

private:
    int volumeMl;
    bool hot;
};
