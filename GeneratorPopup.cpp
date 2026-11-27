#include "GeneratorPopup.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>

#include "LayoutGenerator.hpp"

using namespace geode::prelude;

// Set to 0 if your bindings do not have UndoObject::createWithArray / addToUndoList.
#ifndef LB_ENABLE_UNDO
#define LB_ENABLE_UNDO 1
#endif

namespace {
constexpr std::array<char const*, 5> DIFF_NAMES = {"Easy", "Normal", "Hard", "Harder", "Insane"};
constexpr std::array<char const*, 4> MODE_NAMES = {"Cube only", "Cube + Ship", "Classic", "Everything"};
constexpr std::array<int, 5> LENGTHS = {150, 300, 500, 800, 1200};
constexpr std::array<char const*, 3> START_NAMES = {"Level start", "After last object", "Camera view"};
constexpr std::array<int, 4> COUNTS = {5, 4, 5, 3};
constexpr std::array<char const*, 4> SAVE_KEYS = {"difficulty", "modes", "length", "start"};

uint32_t randomSeed() {
    std::random_device rd;
    return (static_cast<uint32_t>(rd()) % 899999999u) + 1u;
}
}

GeneratorPopup* GeneratorPopup::create(LevelEditorLayer* editor) {
    auto ret = new GeneratorPopup();
    if (ret && ret->init(editor)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool GeneratorPopup::init(LevelEditorLayer* editor) {
    if (!Popup::init(360.f, 285.f)) return false;
    m_editor = editor;
    this->setTitle("Layout Builder");

    if (Mod::get()->getSettingValue<bool>("remember-options")) {
        for (int i = 0; i < 4; ++i) {
            m_values[i] = std::clamp(Mod::get()->getSavedValue<int>(SAVE_KEYS[i], m_values[i]), 0, COUNTS[i] - 1);
        }
    }

    this->addStepper(0, "Difficulty", 82.f);
    this->addStepper(1, "Game modes", 50.f);
    this->addStepper(2, "Length (blocks)", 18.f);
    this->addStepper(3, "Start at", -14.f);

    // seed row
    auto seedLabel = CCLabelBMFont::create("Seed", "goldFont.fnt");
    seedLabel->setScale(0.6f);
    seedLabel->setAnchorPoint({0.f, 0.5f});
    m_mainLayer->addChildAtPosition(seedLabel, Anchor::Left, {20.f, -46.f});

    m_seedInput = TextInput::create(110.f, "Seed");
    m_seedInput->setFilter("0123456789");
    m_seedInput->setMaxCharCount(9);
    m_seedInput->setString(std::to_string(randomSeed()));
    m_mainLayer->addChildAtPosition(m_seedInput, Anchor::Center, {10.f, -46.f});

    auto rndSpr = ButtonSprite::create("Random", 70, true, "bigFont.fnt", "GJ_button_04.png", 30.f, 0.6f);
    auto rndBtn = CCMenuItemSpriteExtra::create(rndSpr, this, menu_selector(GeneratorPopup::onRandomSeed));
    m_buttonMenu->addChildAtPosition(rndBtn, Anchor::Center, {115.f, -46.f});

    // generate button
    auto genSpr = ButtonSprite::create("Generate Layout");
    auto genBtn = CCMenuItemSpriteExtra::create(genSpr, this, menu_selector(GeneratorPopup::onGenerate));
    m_buttonMenu->addChildAtPosition(genBtn, Anchor::Bottom, {0.f, 32.f});

    auto hint = CCLabelBMFont::create("Use the editor undo button (Ctrl+Z on PC) to remove a layout", "chatFont.fnt");
    hint->setScale(0.55f);
    hint->setOpacity(160);
    m_mainLayer->addChildAtPosition(hint, Anchor::Bottom, {0.f, 8.f});

    this->refreshLabels();
    return true;
}

void GeneratorPopup::addStepper(int index, char const* name, float y) {
    auto label = CCLabelBMFont::create(name, "goldFont.fnt");
    label->setScale(0.6f);
    label->setAnchorPoint({0.f, 0.5f});
    m_mainLayer->addChildAtPosition(label, Anchor::Left, {20.f, y});

    m_valueLabels[index] = CCLabelBMFont::create("", "bigFont.fnt");
    m_valueLabels[index]->setScale(0.45f);
    m_mainLayer->addChildAtPosition(m_valueLabels[index], Anchor::Center, {45.f, y});

    auto leftSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
    leftSpr->setScale(0.8f);
    auto left = CCMenuItemSpriteExtra::create(leftSpr, this, menu_selector(GeneratorPopup::onStep));
    left->setTag(index * 2);
    m_buttonMenu->addChildAtPosition(left, Anchor::Center, {-30.f, y});

    auto rightSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
    rightSpr->setScale(0.8f);
    auto right = CCMenuItemSpriteExtra::create(rightSpr, this, menu_selector(GeneratorPopup::onStep));
    right->setTag(index * 2 + 1);
    m_buttonMenu->addChildAtPosition(right, Anchor::Center, {120.f, y});
}

void GeneratorPopup::refreshLabels() {
    m_valueLabels[0]->setString(DIFF_NAMES[m_values[0]]);
    m_valueLabels[1]->setString(MODE_NAMES[m_values[1]]);
    m_valueLabels[2]->setString(std::to_string(LENGTHS[m_values[2]]).c_str());
    m_valueLabels[3]->setString(START_NAMES[m_values[3]]);
    for (auto label : m_valueLabels) label->limitLabelWidth(130.f, 0.45f, 0.2f);
}

void GeneratorPopup::onStep(CCObject* sender) {
    int tag = static_cast<CCNode*>(sender)->getTag();
    int index = tag / 2;
    int dir = (tag % 2) ? 1 : -1;
    int count = COUNTS[index];
    m_values[index] = (m_values[index] + dir + count) % count;
    this->refreshLabels();
}

void GeneratorPopup::onRandomSeed(CCObject*) {
    m_seedInput->setString(std::to_string(randomSeed()));
}

float GeneratorPopup::computeStartX() {
    switch (m_values[3]) {
        case 1: {  // after the last existing object
            float maxX = 0.f;
            bool any = false;
            for (auto object : CCArrayExt<GameObject*>(m_editor->m_objects)) {
                if (!object) continue;
                maxX = std::max(maxX, object->getPositionX());
                any = true;
            }
            return any ? std::ceil((maxX + 120.f) / 30.f) * 30.f : 0.f;
        }
        case 2: {  // left edge of the camera
            auto layer = m_editor->m_objectLayer;
            float scale = layer->getScale();
            if (scale <= 0.f) scale = 1.f;
            return std::max(0.f, std::floor((-layer->getPositionX() / scale) / 30.f) * 30.f);
        }
        default:
            return 0.f;
    }
}

void GeneratorPopup::onGenerate(CCObject*) {
    if (Mod::get()->getSettingValue<bool>("remember-options")) {
        for (int i = 0; i < 4; ++i) Mod::get()->setSavedValue<int>(SAVE_KEYS[i], m_values[i]);
    }

    lb::Settings settings;
    settings.difficulty = static_cast<lb::Difficulty>(m_values[0]);
    settings.modes = static_cast<lb::ModeSet>(m_values[1]);
    settings.lengthBlocks = LENGTHS[m_values[2]];
    settings.startX = this->computeStartX();

    auto seedStr = m_seedInput->getString();
    uint32_t seed = 0;
    auto parsed = utils::numFromString<uint32_t>(seedStr);
    if (parsed.isOk()) seed = parsed.unwrap();
    settings.seed = seed ? seed : randomSeed();

    auto result = lb::generate(settings);

    auto created = CCArray::create();
    for (auto const& p : result.objects) {
        GameObject* object = m_editor->createObject(p.id, CCPoint{p.x, p.y}, false);
        if (!object) continue;
        if (p.rotation != 0.f) object->setRotation(p.rotation);
        created->addObject(object);
    }

#if LB_ENABLE_UNDO
    if (created->count() > 0) {
        m_editor->addToUndoList(UndoObject::createWithArray(created, UndoCommand::Paste), false);
    }
#endif

    for (auto const& line : result.sections) log::info("[Layout Builder] {}", line);

    Notification::create(
        fmt::format("Generated {} objects ({} blocks long)", created->count(), result.columns),
        NotificationIcon::Success
    )->show();

    this->onClose(nullptr);
}
