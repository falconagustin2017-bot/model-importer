#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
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
