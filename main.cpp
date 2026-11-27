#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include "GeneratorPopup.hpp"

using namespace geode::prelude;

// Adds a "Layout" button to the level editor that opens the generator popup.
class $modify(LBEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::get()->getWinSize();

        auto menu = CCMenu::create();
        menu->setID("layout-builder-menu"_spr);
        menu->setContentSize({0.f, 0.f});
        menu->setPosition({winSize.width - 48.f, winSize.height - 118.f});

        auto spr = ButtonSprite::create("Layout");
        spr->setScale(static_cast<float>(Mod::get()->getSettingValue<double>("button-scale")));

        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(LBEditorUI::onLayoutBuilder));
        btn->setID("layout-builder-button"_spr);
        menu->addChild(btn);

        this->addChild(menu, 100);
        return true;
    }

    void onLayoutBuilder(CCObject*) {
        GeneratorPopup::create(m_editorLayer)->show();
    }
};
