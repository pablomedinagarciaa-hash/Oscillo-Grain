#pragma once
#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include <functional>

namespace oscillo_ui {

class PresetBrowserOverlay : public juce::Component, private juce::ListBoxModel {
public:
    explicit PresetBrowserOverlay(OscilloGrainAudioProcessor& p) : processor(p) {
        setOpaque(false);

        searchBox.setTextToShowWhenEmpty("Buscar preset...", juce::Colour(0xFF8AA896));
        searchBox.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF0A1D13));
        searchBox.setColour(juce::TextEditor::textColourId, juce::Colour(0xFFC8FFE0));
        searchBox.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xFF2C6B49));
        searchBox.onTextChange = [this] { rebuildFiltered(); };
        addAndMakeVisible(searchBox);

        static const char* kCats[9] = {
            "Todos", "Favoritos", "Melodias", "Voces", "Half-Time", "Texturas", "Lo-Fi & Grit", "Base", "Usuario"
        };
        for (int i = 0; i < 9; ++i) {
            auto* b = catButtons.add(new juce::TextButton(kCats[i]));
            b->setClickingTogglesState(false);
            b->onClick = [this, cat = juce::String(kCats[i])] {
                selectedCategory = cat;
                rebuildFiltered();
            };
            addAndMakeVisible(b);
        }

        closeBtn.setButtonText("X CERRAR");
        closeBtn.onClick = [this] { setVisible(false); };
        addAndMakeVisible(closeBtn);

        renameBtn.setButtonText("RENOMBRAR");
        renameBtn.onClick = [this] { handleRenameSelected(); };
        addAndMakeVisible(renameBtn);

        deleteBtn.setButtonText("ELIMINAR");
        deleteBtn.onClick = [this] { handleDeleteSelected(); };
        addAndMakeVisible(deleteBtn);

        listBox.setModel(this);
        listBox.setRowHeight(24);
        listBox.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xFF07160F));
        addAndMakeVisible(listBox);

        rebuildFiltered();
    }

    std::function<void()> onPresetSelected;

    void refresh() { rebuildFiltered(); }

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colours::black.withAlpha(0.62f));
        auto box = getLocalBounds().reduced(140, 68).toFloat();
        g.setColour(juce::Colour(0xFF0C2217));
        g.fillRoundedRectangle(box, 8.0f);
        g.setColour(juce::Colour(0xFF39D97D));
        g.drawRoundedRectangle(box, 8.0f, 1.8f);

        g.setColour(juce::Colour(0xFFAEFFD0));
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("OSCILLO-GRAIN // BANCO DE PRESETS (50 FABRICA + USUARIO)",
                   box.reduced(14.0f).removeFromTop(22.0f), juce::Justification::centredLeft);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(154, 80);
        auto top = area.removeFromTop(24);
        closeBtn.setBounds(top.removeFromRight(84));
        area.removeFromTop(6);

        auto searchRow = area.removeFromTop(26);
        searchBox.setBounds(searchRow.removeFromLeft(300));
        searchRow.removeFromLeft(8);
        renameBtn.setBounds(searchRow.removeFromLeft(95));
        searchRow.removeFromLeft(6);
        deleteBtn.setBounds(searchRow.removeFromLeft(85));
        area.removeFromTop(8);

        auto catRow = area.removeFromTop(24);
        const int cw = catRow.getWidth() / catButtons.size();
        for (int i = 0; i < catButtons.size(); ++i)
            catButtons[i]->setBounds(catRow.removeFromLeft(cw).reduced(2, 0));

        area.removeFromTop(8);
        listBox.setBounds(area);
    }

private:
    struct RowItem {
        int combinedIndex = 0;
        bool isUser = false;
        int userIdx = -1;
        juce::String name;
        juce::String category;
    };

    void rebuildFiltered() {
        filtered.clear();
        const auto q = searchBox.getText().trim().toLowerCase();
        const auto& fac = processor.getFactoryPresets();
        const auto& usr = processor.getUserPresets();

        auto pushIfMatch = [&](int idx, bool isU, int uIdx, const oscillo::PresetEntry& e) {
            juce::String nm(e.name);
            juce::String cat(e.category);
            if (selectedCategory == "Favoritos" && !processor.isFavorite(nm)) return;
            if (selectedCategory != "Todos" && selectedCategory != "Favoritos" && cat != selectedCategory) return;
            if (q.isNotEmpty() && !nm.toLowerCase().contains(q) && !cat.toLowerCase().contains(q)) return;
            filtered.push_back({ idx, isU, uIdx, nm, cat });
        };

        for (size_t i = 0; i < fac.size(); ++i)
            pushIfMatch(static_cast<int>(i), false, -1, fac[i]);
        for (size_t i = 0; i < usr.size(); ++i)
            pushIfMatch(static_cast<int>(fac.size() + i), true, static_cast<int>(i), usr[i]);

        listBox.updateContent();
        repaint();
    }

    int getNumRows() override { return static_cast<int>(filtered.size()); }

    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= static_cast<int>(filtered.size())) return;
        const auto& item = filtered[static_cast<size_t>(row)];
        const bool isActive = (item.combinedIndex == processor.getActivePresetIndex());

        if (selected || isActive) {
            g.setColour(isActive ? juce::Colour(0xFF1F6B43) : juce::Colour(0xFF133825));
            g.fillRect(0, 0, w, h);
        } else if (row % 2 == 1) {
            g.setColour(juce::Colours::white.withAlpha(0.03f));
            g.fillRect(0, 0, w, h);
        }

        const bool fav = processor.isFavorite(item.name);
        g.setColour(fav ? juce::Colour(0xFFFF6E7F) : juce::Colour(0xFF4D7B61));
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText(fav ? "*" : "o", 6, 0, 20, h, juce::Justification::centred);

        g.setColour(juce::Colour(0xFFD6FFE8));
        g.setFont(juce::Font(juce::FontOptions(12.5f, isActive ? juce::Font::bold : juce::Font::plain)));
        g.drawText(juce::String(item.combinedIndex + 1).paddedLeft('0', 2) + "  " + item.name,
                   30, 0, w - 160, h, juce::Justification::centredLeft);

        g.setColour(juce::Colour(0xFF6BC995));
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::plain)));
        g.drawText("[" + item.category + "]", w - 125, 0, 118, h, juce::Justification::centredRight);
    }

    void listBoxItemClicked(int row, const juce::MouseEvent& e) override {
        if (row < 0 || row >= static_cast<int>(filtered.size())) return;
        const auto& item = filtered[static_cast<size_t>(row)];
        if (e.x < 28) {
            processor.toggleFavorite(item.name);
            rebuildFiltered();
            return;
        }
        processor.loadPresetByIndex(item.combinedIndex);
        if (onPresetSelected) onPresetSelected();
        repaint();
    }

    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override {
        if (row < 0 || row >= static_cast<int>(filtered.size())) return;
        processor.loadPresetByIndex(filtered[static_cast<size_t>(row)].combinedIndex);
        if (onPresetSelected) onPresetSelected();
        setVisible(false);
    }

    void handleRenameSelected() {
        const int r = listBox.getSelectedRow();
        if (r < 0 || r >= static_cast<int>(filtered.size()) || !filtered[static_cast<size_t>(r)].isUser) return;
        const int uIdx = filtered[static_cast<size_t>(r)].userIdx;
        auto* aw = new juce::AlertWindow("Renombrar Preset", "Nuevo nombre para el preset de usuario:", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor("name", filtered[static_cast<size_t>(r)].name);
        aw->addButton("Guardar", 1);
        aw->addButton("Cancelar", 0);
        aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw, uIdx](int res) {
            if (res == 1) {
                processor.renameUserPreset(uIdx, aw->getTextEditorContents("name"));
                rebuildFiltered();
                if (onPresetSelected) onPresetSelected();
            }
            }), true);
    }

    void handleDeleteSelected() {
        const int r = listBox.getSelectedRow();
        if (r < 0 || r >= static_cast<int>(filtered.size()) || !filtered[static_cast<size_t>(r)].isUser) return;
        processor.deleteUserPreset(filtered[static_cast<size_t>(r)].userIdx);
        rebuildFiltered();
        if (onPresetSelected) onPresetSelected();
    }

    OscilloGrainAudioProcessor& processor;
    juce::TextEditor searchBox;
    juce::OwnedArray<juce::TextButton> catButtons;
    juce::TextButton closeBtn, renameBtn, deleteBtn;
    juce::ListBox listBox;
    juce::String selectedCategory = "Todos";
    std::vector<RowItem> filtered;
};

} // namespace oscillo_ui
