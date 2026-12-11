#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include "ModelView.hpp"
#include "PlacePopup.hpp"

using namespace geode::prelude;

// Written for Geode 5.x (Popup is not templated, async file picking).
class ModelPopup : public Popup {
protected:
    ModelView* m_view = nullptr;
    TextInput* m_pathInput = nullptr;
    TextInput* m_angleInputs[3] = {nullptr, nullptr, nullptr};
    CCLabelBMFont* m_status = nullptr;
    CCMenuItemToggler* m_wireToggle = nullptr;
    async::TaskHolder<Result<std::optional<std::filesystem::path>>> m_pickHolder;

    bool init() {
        if (!Popup::init(480.f, 300.f)) return false;

        this->setTitle("3D Model Importer");
        auto mod = Mod::get();

        // ---------- preview ----------
        auto bg = CCScale9Sprite::create("square02_001.png", {0, 0, 80, 80});
        bg->setContentSize({220, 210});
        bg->setOpacity(110);
        bg->setPosition({125, 150});
        m_mainLayer->addChild(bg);

        m_view = ModelView::create(220, 210);
        m_view->setPosition({15, 45});
        m_mainLayer->addChild(m_view);

        m_status = CCLabelBMFont::create("No model loaded", "chatFont.fnt");
        m_status->setScale(0.6f);
        m_status->setPosition({125, 28});
        m_mainLayer->addChild(m_status);

        auto menu = CCMenu::create();
        menu->setContentSize(m_size);
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        // ---------- file row ----------
        m_pathInput = TextInput::create(165.f, "Path to .obj / .stl");
        m_pathInput->setMaxCharCount(300);
        m_pathInput->setPosition({337, 240});
        m_mainLayer->addChild(m_pathInput);

        auto pickSpr = ButtonSprite::create("Pick", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        auto pickBtn = CCMenuItemSpriteExtra::create(pickSpr, this, menu_selector(ModelPopup::onPick));
        pickBtn->setPosition({448, 240});
        menu->addChild(pickBtn);

        auto importSpr = ButtonSprite::create("Import", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto importBtn = CCMenuItemSpriteExtra::create(importSpr, this, menu_selector(ModelPopup::onImport));
        importBtn->setPosition({357, 205});
        menu->addChild(importBtn);

        // ---------- wireframe toggle ----------
        m_wireToggle = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(ModelPopup::onWireToggle), 0.6f);
        m_wireToggle->setPosition({268, 170});
        bool wire = mod->getSavedValue<bool>("wireframe", mod->getSettingValue<bool>("default-wireframe"));
        m_wireToggle->toggle(wire);
        menu->addChild(m_wireToggle);
        m_view->setWireframe(wire);

        auto wireLabel = CCLabelBMFont::create("Wireframe (lines only)", "bigFont.fnt");
        wireLabel->setScale(0.4f);
        wireLabel->setAnchorPoint({0.f, 0.5f});
        wireLabel->setPosition({286, 170});
        m_mainLayer->addChild(wireLabel);

        // ---------- angle tab ----------
        auto angleLabel = CCLabelBMFont::create("Angle (degrees)", "goldFont.fnt");
        angleLabel->setScale(0.55f);
        angleLabel->setPosition({357, 143});
        m_mainLayer->addChild(angleLabel);

        char const* axes[3] = {"X", "Y", "Z"};
        char const* keys[3] = {"angle-x", "angle-y", "angle-z"};
        float xs[3] = {285.f, 357.f, 429.f};
        Vec3 saved;
        float* sv[3] = {&saved.x, &saved.y, &saved.z};
        for (int i = 0; i < 3; i++) {
            auto lbl = CCLabelBMFont::create(axes[i], "bigFont.fnt");
            lbl->setScale(0.45f);
            lbl->setPosition({xs[i], 125});
            m_mainLayer->addChild(lbl);

            auto input = TextInput::create(62.f, "0");
            input->setCommonFilter(CommonFilter::Float);
            input->setMaxCharCount(8);
            input->setPosition({xs[i], 100});
            *sv[i] = mod->getSavedValue<float>(keys[i], 0.f);
            input->setString(fmt::format("{:.1f}", *sv[i]));
            m_mainLayer->addChild(input);
            m_angleInputs[i] = input;
        }
        m_view->setAngle(saved);

        auto applySpr = ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(ModelPopup::onApply));
        applyBtn->setPosition({310, 62});
        menu->addChild(applyBtn);

        auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.7f);
        auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(ModelPopup::onReset));
        resetBtn->setPosition({405, 62});
        menu->addChild(resetBtn);

        auto minusSpr = ButtonSprite::create("Y -15", "goldFont.fnt", "GJ_button_04.png", 0.6f);
        auto minusBtn = CCMenuItemSpriteExtra::create(minusSpr, this, menu_selector(ModelPopup::onNudge));
        minusBtn->setTag(-15);
        minusBtn->setPosition({285, 28});
        menu->addChild(minusBtn);

        auto plusSpr = ButtonSprite::create("Y +15", "goldFont.fnt", "GJ_button_04.png", 0.6f);
        auto plusBtn = CCMenuItemSpriteExtra::create(plusSpr, this, menu_selector(ModelPopup::onNudge));
        plusBtn->setTag(15);
        plusBtn->setPosition({350, 28});
        menu->addChild(plusBtn);

        // Only inside the level editor: build the wireframe out of real objects.
        if (LevelEditorLayer::get()) {
            auto edSpr = ButtonSprite::create("To editor", "goldFont.fnt", "GJ_button_02.png", 0.6f);
            auto edBtn = CCMenuItemSpriteExtra::create(edSpr, this, menu_selector(ModelPopup::onToEditor));
            edBtn->setPosition({430, 28});
            menu->addChild(edBtn);
        }

        // Reload the last model, if any.
        auto last = mod->getSavedValue<std::string>("last-path", "");
        if (!last.empty()) {
            m_pathInput->setString(last);
            std::error_code ec;
            std::filesystem::path p(last);
            if (std::filesystem::exists(p, ec)) this->loadFromPath(p, false);
        }

        return true;
    }

    static std::string trimPath(std::string s) {
        auto isJunk = [](char c) { return c == '"' || c == '\'' || c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
        while (!s.empty() && isJunk(s.front())) s.erase(s.begin());
        while (!s.empty() && isJunk(s.back())) s.pop_back();
        return s;
    }

    void loadFromPath(std::filesystem::path const& path, bool notify = true) {
        std::error_code ec;
        if (!std::filesystem::exists(path, ec)) {
            FLAlertLayer::create("Import failed", "File not found.", "OK")->show();
            return;
        }
        auto res = modelio::loadModel(path);
        if (res.isErr()) {
            FLAlertLayer::create("Import failed", res.unwrapErr(), "OK")->show();
            return;
        }
        Model m = std::move(res.unwrap());
        m_status->setString(
            fmt::format("{} | {} verts, {} edges", m.name, m.verts.size(), m.edges.size()).c_str()
        );
        m_status->limitLabelWidth(215.f, 0.6f, 0.2f);
        m_view->setModel(std::move(m));
        Mod::get()->setSavedValue<std::string>("last-path", utils::string::pathToString(path));
        if (notify) Notification::create("Model imported", NotificationIcon::Success)->show();
    }

    Vec3 readAngles() {
        Vec3 a;
        a.x = utils::numFromString<float>(m_angleInputs[0]->getString()).unwrapOr(0.f);
        a.y = utils::numFromString<float>(m_angleInputs[1]->getString()).unwrapOr(0.f);
        a.z = utils::numFromString<float>(m_angleInputs[2]->getString()).unwrapOr(0.f);
        return a;
    }

    void writeAngles(Vec3 a) {
        m_angleInputs[0]->setString(fmt::format("{:.1f}", a.x));
        m_angleInputs[1]->setString(fmt::format("{:.1f}", a.y));
        m_angleInputs[2]->setString(fmt::format("{:.1f}", a.z));
    }

    void applyAngles(Vec3 a) {
        m_view->setAngle(a);
        auto mod = Mod::get();
        mod->setSavedValue<float>("angle-x", a.x);
        mod->setSavedValue<float>("angle-y", a.y);
        mod->setSavedValue<float>("angle-z", a.z);
    }

    void onPick(CCObject*) {
        file::FilePickOptions opts;
        opts.filters.push_back({"3D models", {"*.obj", "*.stl"}});
        m_pickHolder.spawn(
            file::pick(file::PickMode::OpenFile, opts),
            [this](Result<std::optional<std::filesystem::path>> result) {
                if (!result.isOk()) return;
                auto picked = result.unwrap();
                if (!picked) return; // user cancelled
                m_pathInput->setString(utils::string::pathToString(*picked));
                this->loadFromPath(*picked);
            }
        );
    }

    void onImport(CCObject*) {
        auto s = trimPath(m_pathInput->getString());
        if (s.empty()) {
            FLAlertLayer::create("Import", "Type a file path or press Pick.", "OK")->show();
            return;
        }
        this->loadFromPath(std::filesystem::path(s));
    }

    void onWireToggle(CCObject* sender) {
        // The toggler reports its state from before the click.
        bool on = !static_cast<CCMenuItemToggler*>(sender)->isToggled();
        m_view->setWireframe(on);
        Mod::get()->setSavedValue<bool>("wireframe", on);
    }

    void onToEditor(CCObject*) {
        if (!m_view->hasModel()) {
            FLAlertLayer::create("No model", "Import a model first.", "OK")->show();
            return;
        }
        // The current angle in the boxes is what gets built.
        this->applyAngles(this->readAngles());
        PlacePopup::create(m_view->getModel(), m_view->getAngle())->show();
    }

    void onApply(CCObject*) {
        this->applyAngles(this->readAngles());
    }

    void onReset(CCObject*) {
        Vec3 zero;
        this->writeAngles(zero);
        this->applyAngles(zero);
    }

    void onNudge(CCObject* sender) {
        Vec3 a = this->readAngles();
        a.y += static_cast<float>(static_cast<CCNode*>(sender)->getTag());
        while (a.y > 360.f) a.y -= 360.f;
        while (a.y < -360.f) a.y += 360.f;
        this->writeAngles(a);
        this->applyAngles(a);
    }

public:
    static ModelPopup* create() {
        auto ret = new ModelPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};
