#pragma once

#include "gui/button.hpp"
#include "gui/clickButton.hpp"
#include "gui/textBox.hpp"
#include "gui/core/widget.hpp"

#include <glm/glm.hpp>

namespace Gui {
class Font;

class SplitStackDialog
    : public Widget
{
public:
    // Layout follows the original game's "Select amount" dialog
    static constexpr auto sDims = glm::vec2{108, 82};
    using Callback = std::function<void(bool, unsigned)>;

    SplitStackDialog(
        glm::vec2 pos,
        const Font& font);
    
    // maxAmount: most that can be given; stackSize: size of the whole stack
    // allowShare: show "Share with party" (giving to a party member)
    void BeginSplitDialog(
        Callback&& callback,
        unsigned maxAmount,
        unsigned stackSize,
        bool allowShare);

    bool OnKeyEvent(const KeyEvent& event) override;

    // Called when the dialog is cancelled with Escape
    void SetCancelCallback(std::function<void()>&& cancel) { mCancel = std::move(cancel); }

private:
    void Increase();
    void Decrease();
    void SetToMinimum();
    void SetToMaximum();
    void UpdateAmountText();
    void TransferItem(bool share);
    void AddChildren(bool allowShare);

private:
    const Font& mFont;

    Button mFrame;

    TextBox mTitle;
    ClickButton mGive;
    ClickButton mMinimum;
    ClickButton mDecrease;
    ClickButton mIncrease;
    ClickButton mMaximum;
    ClickButton mShare;
    
    std::function<void(bool, unsigned)> mTransfer;
    std::function<void()> mCancel;

    unsigned mAmount;
    unsigned mMaxAmount;
    unsigned mStackSize;
};

}
