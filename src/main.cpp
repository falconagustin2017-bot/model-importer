#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include "ModelPopup.hpp"

using namespace geode::prelude;

class $modify(ModelMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto spr = CircleButtonSprite::create(
            CCLabelBMFont::create("3D", "bigFont.fnt"),
            CircleBaseColor::Green,
            CircleBaseSize::Medium
        );
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ModelMenuLayer::onOpenImporter));
        btn->setID("model-importer-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }
        return true;
    }

    void onOpenImporter(CCObject*) {
        ModelPopup::create()->show();
    }
};

// Adds the same green "3D" button inside the level editor.
class $modify(ModelEditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;

        auto spr = CircleButtonSprite::create(
            CCLabelBMFont::create("3D", "bigFont.fnt"),
            CircleBaseColor::Green,
            CircleBaseSize::Small
        );
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ModelEditorUI::onOpenImporter));
        btn->setID("model-importer-editor-button"_spr);

        auto winSize = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("model-importer-editor-menu"_spr);
        menu->setPosition({winSize.width - 30.f, winSize.height - 130.f});
        menu->addChild(btn);
        btn->setPosition({0.f, 0.f});
        this->addChild(menu, 100);
        return true;
    }

    void onOpenImporter(CCObject*) {
        ModelPopup::create()->show();
    }
};
