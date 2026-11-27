#pragma once

#include <Geode/Geode.hpp>

// Written for Geode v5 (Geometry Dash 2.2081), where Popup is a normal class
// and takes its arguments in its own init().
class GeneratorPopup : public geode::Popup {
protected:
    LevelEditorLayer* m_editor = nullptr;
    geode::TextInput* m_seedInput = nullptr;
    cocos2d::CCLabelBMFont* m_valueLabels[4] = {nullptr, nullptr, nullptr, nullptr};
    int m_values[4] = {1, 2, 2, 0};  // difficulty, modes, length, start position

    bool init(LevelEditorLayer* editor);
    void addStepper(int index, char const* name, float y);
    void refreshLabels();
    float computeStartX();

    void onStep(cocos2d::CCObject* sender);
    void onRandomSeed(cocos2d::CCObject*);
    void onGenerate(cocos2d::CCObject*);

public:
    static GeneratorPopup* create(LevelEditorLayer* editor);
};
