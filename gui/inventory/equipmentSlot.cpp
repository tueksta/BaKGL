#include "gui/inventory/equipmentSlot.hpp"

#include "gui/inventory/inventorySlot.hpp"
#include "gui/icons.hpp"
#include "gui/core/widget.hpp"

#include <glm/glm.hpp>

namespace Gui {

EquipmentSlot::EquipmentSlot(
    glm::vec2 pos,
    glm::vec2 dims,
    const Icons& mIcons,
    std::optional<int> blankIcon)
:
    Widget{
        RectTag{},
        pos,
        dims,
        glm::vec4{},
        true
    },
    mBlank{}
{
    if (blankIcon)
    {
        const auto [spriteSheet, texture, _] = mIcons.GetInventoryIcon(*blankIcon);
        mBlank.emplace(ImageTag{}, spriteSheet, texture, glm::vec2{0}, dims, true);
    }
    ClearItem();
}

void EquipmentSlot::PropagateUp(const DragEvent& event)
{
    // Display blank slot image when you lift the equipment off the slot
    if (mBlank)
    {
        evaluate_if<DragStarted>(event, [&](const auto&){
                AddChildFront(&*mBlank);
            });

        evaluate_if<DragEnded>(event, [&](const auto&){
                RemoveChild(&*mBlank);
            });
    }

    Widget::PropagateUp(event);
}

void EquipmentSlot::ClearItem()
{
    ClearChildren();
    if (mBlank)
        AddChildBack(&*mBlank);
}

bool EquipmentSlot::HasItem() const
{
    return bool{mItem};
}

InventorySlot& EquipmentSlot::GetInventorySlot()
{
    return *mItem;
}

}
