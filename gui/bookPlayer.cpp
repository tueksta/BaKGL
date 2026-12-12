#include "gui/bookPlayer.hpp"

#include "bak/fileBufferFactory.hpp"
#include "bak/textureFactory.hpp"

#include "graphics/sprites.hpp"

#include "gui/backgrounds.hpp"
#include "gui/fontManager.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace Gui {

namespace {
// Page numbers are stored as numbers; the original shows them in Roman
// numerals (404 = CDIV)
std::string ToRoman(unsigned n)
{
    static constexpr std::pair<unsigned, const char*> sNumerals[] = {
        {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"},
        {100, "C"}, {90, "XC"}, {50, "L"}, {40, "XL"},
        {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
    std::string result{};
    for (const auto& [value, numeral] : sNumerals)
    {
        while (n >= value)
        {
            result += numeral;
            n -= value;
        }
    }
    return result;
}
}

BookPlayer::BookPlayer(
    Graphics::SpriteManager& spriteManager,
    const Font& font,
    const Backgrounds& background,
    std::function<void()> finishedBook)
:
    mSpriteManager{spriteManager},
    mSpriteSheet{spriteManager.AddTemporarySpriteSheet()},
    mFont{font},
    mTextures{},
    mBackground{
       ImageTag{},
       background.GetSpriteSheet(),
       background.GetScreen("BOOK.SCX"),
       {0, 0},
       {320, 200},
       true},
    mTextBox{{}, {}},
    mPageNumber{{23, 183}, {80, 16}},
    mFinishedBook{std::move(finishedBook)}
{
    auto bookTextures = Graphics::TextureStore{};
    BAK::TextureFactory::AddToTextureStore(
        mTextures, "BOOK.BMX", "BOOK.PAL");
    spriteManager.GetSpriteSheet(mSpriteSheet->mSpriteSheet).LoadTexturesGL(mTextures);
}

void BookPlayer::PlayBook(std::string book)
{
    auto fb = BAK::FileBufferFactory::Get().CreateDataBuffer(book);
    mBook = BAK::LoadBook(fb);
    mCurrentPage = 0;
    mPagesShown = 0;

    std::stringstream ss{};

    ss << "    ";
    for (const auto& p : mBook->mPages[mCurrentPage].mParagraphs)
    {
        ss << "    ";
        for (const auto& t : p.mText)
        {
            if ((static_cast<unsigned>(t.mFontStyle) & static_cast<unsigned>(BAK::FontStyle::Italic)) != 0)
            {
                ss << '\xf3';
            }
            ss << t.mText;
        }
        ss << "\n\xf8";
    }
    mText = ss.str();

    RenderPage(mBook->mPages[mCurrentPage]);
}

void BookPlayer::AdvancePage()
{
    if (mText.empty())
    {
        mFinishedBook();
        return;
    }
    mCurrentPage++;
    mPagesShown++;
    if (mCurrentPage == mBook->mPages.size())
    {
        mCurrentPage = 0;
    }

    RenderPage(mBook->mPages[mCurrentPage]);
}

void BookPlayer::RenderPage(const BAK::Page& page)
{
    Logging::LogDebug(__FUNCTION__) << page << "\n";

    mBackground.ClearChildren();
    mImages.clear();
    for (const auto& image : page.mImages)
    {
        auto pos = image.mPos / 2;
        auto dims = mTextures.GetTexture(image.mImage).GetDims() / 2;
        mImages.emplace_back(Widget{
            ImageTag{},
            mSpriteSheet->mSpriteSheet,
            Graphics::TextureIndex{image.mImage},
            pos,
            dims,
            false});
        if (image.mMirroring == BAK::Mirroring::HorizontalAndVertical)
        {
            mImages.back().SetPosition(pos + dims);
            mImages.back().SetDimensions(-dims);
        }
    }

    for (auto& w : mImages)
    {
        mBackground.AddChildBack(&w);
    }

    mTextBox.SetJustify(true);
    mTextBox.SetPosition(mBook->mPages[mCurrentPage].mOffset / 2);
    // A little narrower than the page's text area: the original keeps a
    // wider right margin (its lines end left of where ours did)
    constexpr auto sRightMargin = 3.0f;
    // The original writes further down the page than the page's text
    // area says (about two more lines)
    constexpr auto sExtraHeight = 18.0f;
    mTextBox.SetDimensions(
        glm::vec2{mBook->mPages[mCurrentPage].mDims / 2}
        + glm::vec2{-sRightMargin, sExtraHeight});

    // Lines next to the big initial start right of it, so the text flows
    // around it like in the original.
    {
        const auto boxPos = glm::vec2{page.mOffset / 2};
        const auto boxWidth = static_cast<float>(page.mDims.x / 2);
        std::vector<glm::vec4> blocks{}; // x0, y0, x1, y1 in box coordinates
        // (The page's reserved areas are larger than the initial and made
        // the text keep too far away, so the picture itself is used.)
        for (const auto& image : page.mImages)
        {
            const auto p = glm::vec2{image.mPos / 2} - boxPos;
            const auto d = glm::vec2{mTextures.GetTexture(image.mImage).GetDims() / 2};
            // Only pictures reaching into the left part of the text area
            if (p.x + d.x > 0 && p.x < boxWidth * 0.3f && p.y + d.y > 0)
                blocks.emplace_back(p.x, p.y, p.x + d.x, p.y + d.y);
        }
        // Negative: the line may start a little under the letter's tail
        constexpr auto sGap = -1.5f;
        mTextBox.SetLineIndent([blocks](float top, float bottom){
            auto indent = 0.0f;
            for (const auto& b : blocks)
            {
                if (bottom > b.y && top < b.w)
                    indent = std::max(indent, b.z + sGap);
            }
            return indent;
        });
    }
    auto [pos, remaining] = mTextBox.SetText(mFont, mText, false, false, false, 1.0, 2.0);
    mText = remaining;
    Logging::LogDebug(__FUNCTION__) << "Remaining text: [" << mText << "]\n";
    if (mText.find_first_not_of(" \n\t\xf8\xf3") == std::string::npos)
    {
        mText = "";
    }

    mBackground.AddChildBack(&mTextBox);

    if (page.mShowPageNumber != 0 && page.mDisplayNumber != 0)
    {
        // The text flows on over the book's page layout(s), so count on
        // from the first page's number: CDIV, CDV, CDVI...
        const auto number = mBook->mPages.front().mDisplayNumber + mPagesShown;
        // The text box stops at the first line that doesn't fit in full
        // height, so the box must be taller than the unscaled font
        mPageNumber.SetDimensions(glm::vec2{100, mFont.GetFont().GetHeight() + 2});
        const auto [numberEnd, _] = mPageNumber.SetText(
            mFont, ToRoman(number), false, false, false, 1.0, 2.0);
        // Like a book: even pages numbered at the bottom left, odd pages at
        // the bottom right (right aligned)
        constexpr auto sLeftX = 23.0f;
        constexpr auto sRightEdge = 294.0f;
        const auto x = (number % 2 == 1) ? sRightEdge - numberEnd.x : sLeftX;
        mPageNumber.SetPosition(glm::vec2{x, 183.0f});
        mBackground.AddChildBack(&mPageNumber);
    }
}

Widget* BookPlayer::GetBackground()
{
    return &mBackground;
}
}
