#include "gui/inventory/splitStackDialog.hpp"

#include "gui/button.hpp"
#include "gui/clickButton.hpp"
#include "gui/textBox.hpp"
#include "gui/core/widget.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <sstream>

namespace Gui {

SplitStackDialog::SplitStackDialog(
    glm::vec2 pos,
    const Font& font)
:
    Widget{
        RectTag{},
        pos,
        sDims,
        glm::vec4{1.0, 0, 0, .3},
        true},
    mFont{font},
    mFrame{
        glm::vec2{0},
        sDims,
        Color::buttonBackground,
        Color::buttonHighlight,
        Color::buttonShadow
    },
    mTitle{
        {0, 4},
        {sDims.x, 12}
    },
    mGive{
        {12, 19},
        {84, 15},
        mFont,
        "Give",
        [this]{ TransferItem(false); }
    },
    mMinimum{
        {12, 39},
        {16, 15},
        mFont,
        "<<",
        [this]{ SetToMinimum(); }
    },
    mDecrease{
        {32, 39},
        {16, 15},
        mFont,
        "<",
        [this]{ Decrease(); }
    },
    mIncrease{
        {60, 39},
        {16, 15},
        mFont,
        ">",
        [this]{ Increase(); }
    },
    mMaximum{
        {80, 39},
        {16, 15},
        mFont,
        ">>",
        [this]{ SetToMaximum(); }
    },
    mShare{
        {12, 58},
        {84, 15},
        mFont,
        "Share with party",
        [this]{ TransferItem(true); }
    },
    mTransfer{},
    mAmount{0},
    mMaxAmount{0},
    mStackSize{0}
{
    ASSERT(!mTransfer);
    mTitle.SetText(mFont, "Select amount:", true);
    AddChildren(true);
}

void SplitStackDialog::AddChildren(bool allowShare)
{
    ClearChildren();
    AddChildBack(&mFrame);
    AddChildBack(&mTitle);
    AddChildBack(&mGive);
    AddChildBack(&mMinimum);
    AddChildBack(&mDecrease);
    AddChildBack(&mIncrease);
    AddChildBack(&mMaximum);
    if (allowShare)
    {
        AddChildBack(&mShare);
    }
}

void SplitStackDialog::BeginSplitDialog(
    Callback&& callback,
    unsigned maxAmount,
    unsigned stackSize,
    bool allowShare)
{
    AddChildren(allowShare);
    mTransfer = std::move(callback);
    mAmount = maxAmount;
    mMaxAmount = maxAmount;
    mStackSize = stackSize;
    UpdateAmountText();
}

void SplitStackDialog::Increase()
{
    if (++mAmount > mMaxAmount) mAmount = mMaxAmount;
    UpdateAmountText();
}

void SplitStackDialog::Decrease()
{
    if (mAmount > 1) mAmount--;
    UpdateAmountText();
}

void SplitStackDialog::SetToMinimum()
{
    mAmount = std::min(1u, mMaxAmount);
    UpdateAmountText();
}

void SplitStackDialog::SetToMaximum()
{
    mAmount = mMaxAmount;
    UpdateAmountText();
}

void SplitStackDialog::UpdateAmountText()
{
    std::stringstream ss{};
    ss << "#Give: " << mAmount;
    if (mAmount == mStackSize)
    {
        ss << " (All)";
    }
    mGive.SetText(ss.str());
}

void SplitStackDialog::TransferItem(bool share)
{
    ASSERT(mTransfer);
    mTransfer(share, mAmount);
}

// Escape cancels: nothing is transferred
bool SplitStackDialog::OnKeyEvent(const KeyEvent& event)
{
    if (IsEscape(event))
    {
        if (mCancel)
        {
            mCancel();
        }
        return true;
    }
    return Widget::OnKeyEvent(event);
}

}
