#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/cocos.hpp>

// Ayudas pequeñas para armar los popups.
namespace ad::ui {

inline cocos2d::CCLabelBMFont* label(
    cocos2d::CCNode* parent, char const* text, float x, float y, float scale = 0.4f,
    char const* font = "bigFont.fnt"
) {
    auto node = cocos2d::CCLabelBMFont::create(text, font);
    node->setPosition({x, y});
    node->setScale(scale);
    parent->addChild(node);
    return node;
}

inline CCMenuItemSpriteExtra* button(
    cocos2d::CCMenu* menu, char const* text, float x, float y, float scale,
    geode::Function<void()> action, char const* background = "GJ_button_01.png"
) {
    auto sprite = ButtonSprite::create(text, "bigFont.fnt", background, 0.8f);
    sprite->setScale(scale);
    auto item = geode::cocos::CCMenuItemExt::createSpriteExtra(
        sprite, [action = std::move(action)](CCMenuItemSpriteExtra*) mutable { action(); }
    );
    item->setPosition({x, y});
    menu->addChild(item);
    return item;
}

inline CCMenuItemSpriteExtra* arrow(
    cocos2d::CCMenu* menu, bool pointsRight, float x, float y, geode::Function<void()> action
) {
    auto sprite = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    sprite->setFlipX(pointsRight);
    sprite->setScale(0.45f);
    auto item = geode::cocos::CCMenuItemExt::createSpriteExtra(
        sprite, [action = std::move(action)](CCMenuItemSpriteExtra*) mutable { action(); }
    );
    item->setPosition({x, y});
    menu->addChild(item);
    return item;
}

inline geode::TextInput* input(
    cocos2d::CCNode* parent, float x, float y, float width, std::string const& value,
    char const* filter, size_t maxChars
) {
    auto node = geode::TextInput::create(width, "", "bigFont.fnt");
    node->setFilter(filter);
    node->setMaxCharCount(maxChars);
    node->setString(value);
    node->setPosition({x, y});
    node->setScale(0.75f);
    parent->addChild(node);
    return node;
}

inline int intValue(geode::TextInput* input, int fallback, int lo, int hi) {
    auto value = geode::utils::numFromString<int>(input->getString()).unwrapOr(fallback);
    return std::clamp(value, lo, hi);
}

} // namespace ad::ui
