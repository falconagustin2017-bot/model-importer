#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>
#include "Project.hpp"

using namespace geode::prelude;

// Places the wireframe of the model into the level editor, one object per edge.
class PlacePopup : public Popup {
protected:
    Model m_model;
    Vec3 m_angle;
    TextInput* m_idInput = nullptr;
    TextInput* m_sizeInput = nullptr;
    TextInput* m_thickInput = nullptr;

    bool init(Model model, Vec3 angle) {
        if (!Popup::init(310.f, 250.f)) return false;
        this->setTitle("Build in editor");

        m_model = std::move(model);
        m_angle = angle;
        auto mod = Mod::get();

        auto addLabel = [&](char const* text, float y) {
            auto lbl = CCLabelBMFont::create(text, "bigFont.fnt");
            lbl->setScale(0.4f);
            lbl->setAnchorPoint({0.f, 0.5f});
            lbl->setPosition({18.f, y});
            m_mainLayer->addChild(lbl);
        };

        auto menu = CCMenu::create();
        menu->setContentSize(m_size);
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        // object id
        addLabel("Stick object ID", 195.f);
        m_idInput = TextInput::create(80.f, "1");
        m_idInput->setCommonFilter(CommonFilter::Uint);
        m_idInput->setMaxCharCount(5);
        m_idInput->setPosition({240.f, 195.f});
        m_idInput->setString(fmt::format("{}", mod->getSavedValue<int>("stick-id", 1)));
        m_mainLayer->addChild(m_idInput);

        auto useSpr = ButtonSprite::create("Use selected object", "goldFont.fnt", "GJ_button_04.png", 0.6f);
        auto useBtn = CCMenuItemSpriteExtra::create(useSpr, this, menu_selector(PlacePopup::onUseSelected));
        useBtn->setPosition({155.f, 160.f});
        menu->addChild(useBtn);

        // size
        addLabel("Size (blocks wide)", 125.f);
        m_sizeInput = TextInput::create(80.f, "12");
        m_sizeInput->setCommonFilter(CommonFilter::Float);
        m_sizeInput->setMaxCharCount(6);
        m_sizeInput->setPosition({240.f, 125.f});
        m_sizeInput->setString(fmt::format("{}", mod->getSavedValue<float>("place-size", 12.f)));
        m_mainLayer->addChild(m_sizeInput);

        // thickness
        addLabel("Thickness (scale)", 90.f);
        m_thickInput = TextInput::create(80.f, "0.1");
        m_thickInput->setCommonFilter(CommonFilter::Float);
        m_thickInput->setMaxCharCount(6);
        m_thickInput->setPosition({240.f, 90.f});
        m_thickInput->setString(fmt::format("{}", mod->getSavedValue<float>("place-thick", 0.1f)));
        m_mainLayer->addChild(m_thickInput);

        auto info = CCLabelBMFont::create(
            fmt::format("{} lines will be placed", m_model.edges.size()).c_str(), "chatFont.fnt"
        );
        info->setScale(0.6f);
        info->setPosition({155.f, 60.f});
        m_mainLayer->addChild(info);

        auto placeSpr = ButtonSprite::create("Place", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto placeBtn = CCMenuItemSpriteExtra::create(placeSpr, this, menu_selector(PlacePopup::onPlace));
        placeBtn->setPosition({155.f, 30.f});
        menu->addChild(placeBtn);

        return true;
    }

    void onUseSelected(CCObject*) {
        auto ui = EditorUI::get();
        GameObject* obj = nullptr;
        if (ui) {
            obj = ui->m_selectedObject;
            if (!obj && ui->m_selectedObjects && ui->m_selectedObjects->count() > 0) {
                obj = static_cast<GameObject*>(ui->m_selectedObjects->objectAtIndex(0));
            }
        }
        if (!obj) {
            FLAlertLayer::create(
                "Nothing selected",
                "Close this window, select ONE object in the editor (the stick you want to use), "
                "then open this window again and press the button.",
                "OK"
            )->show();
            return;
        }
        m_idInput->setString(fmt::format("{}", obj->m_objectID));
    }

    void onPlace(CCObject*) {
        auto lel = LevelEditorLayer::get();
        if (!lel) {
            FLAlertLayer::create("Not in the editor", "Open this from inside the level editor.", "OK")->show();
            return;
        }

        int id = utils::numFromString<int>(m_idInput->getString()).unwrapOr(0);
        float size = utils::numFromString<float>(m_sizeInput->getString()).unwrapOr(0.f);
        float thick = utils::numFromString<float>(m_thickInput->getString()).unwrapOr(0.f);
        if (id <= 0 || size <= 0.f) {
            FLAlertLayer::create("Invalid values", "The object ID and the size must be bigger than 0.", "OK")->show();
            return;
        }

        constexpr size_t kMaxLines = 4000;
        if (m_model.edges.size() > kMaxLines) {
            FLAlertLayer::create(
                "Model too detailed",
                fmt::format(
                    "This model has {} lines and the limit is {}. Use a simpler (low-poly) model.",
                    m_model.edges.size(), kMaxLines
                ),
                "OK"
            )->show();
            return;
        }

        auto mod = Mod::get();
        mod->setSavedValue<int>("stick-id", id);
        mod->setSavedValue<float>("place-size", size);
        mod->setSavedValue<float>("place-thick", thick);

        auto segs = projectSegments(m_model, m_angle, size * 30.f * 0.5f);

        // Put the model in the middle of what the editor camera is looking at.
        auto winSize = CCDirector::get()->getWinSize();
        auto layer = lel->m_objectLayer;
        float sc = layer->getScale();
        if (sc <= 0.f) sc = 1.f;
        CCPoint center = ccp(
            (winSize.width * 0.5f - layer->getPositionX()) / sc,
            (winSize.height * 0.5f - layer->getPositionY()) / sc
        );

        constexpr float kPi = 3.14159265358979f;
        auto created = CCArray::create();
        int count = 0;
        for (auto const& s : segs) {
            float dx = s.b.x - s.a.x, dy = s.b.y - s.a.y;
            float len = std::sqrt(dx * dx + dy * dy);
            if (len < 0.5f) continue;

            CCPoint mid = ccp(center.x + (s.a.x + s.b.x) * 0.5f, center.y + (s.a.y + s.b.y) * 0.5f);
            auto obj = lel->createObject(id, mid, false);
            if (!obj) {
                if (count == 0) {
                    FLAlertLayer::create("Invalid object", "The editor could not create an object with that ID.", "OK")->show();
                    return;
                }
                continue;
            }

            CCSize cs = obj->getContentSize();
            float baseW = cs.width > 1.f ? cs.width : 30.f;

            obj->setRotation(-std::atan2(dy, dx) * 180.f / kPi); // GD rotates clockwise
            obj->updateCustomScaleX(len / baseW);
            if (thick > 0.f) obj->updateCustomScaleY(thick);

            created->addObject(obj);
            count++;
        }

        if (auto ui = EditorUI::get()) ui->selectObjects(created, true);

        Notification::create(fmt::format("Placed {} lines", count), NotificationIcon::Success)->show();
        this->onClose(nullptr);
    }

public:
    static PlacePopup* create(Model model, Vec3 angle) {
        auto ret = new PlacePopup();
        if (ret->init(std::move(model), angle)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};
