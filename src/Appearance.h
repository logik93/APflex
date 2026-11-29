// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace apflex::ui
{
using namespace juce;
struct Palette
{
    Colour background {0xff090a14}, panel {0xff111224}, field {0xff1d2038}, line {0xff2c2e4c};
    Colour text {0xffe6e7f5}, muted {0xff9ca3c4}, cyan {0xff22ddfa}, violet {0xff9a78ff};
    String face = Font::getDefaultSansSerifFontName();
    inline static constexpr std::array<const char*, 8> keys {
        "Background", "Panel", "Control", "Outline", "Text", "Caption", "Accent", "Secondary"
    };
    std::array<Colour*, 8> colours() { return {&background, &panel, &field, &line, &text, &muted, &cyan, &violet}; }
    Colour route(int index) const
    {
        if (index == 1) return cyan.interpolatedWith(violet, .5f);
        return index == 0 ? cyan : violet;
    }

    static Palette factory(int index)
    {
        Palette result;
        if (index == 1 || index == 2)
        {
            constexpr std::array<uint32, 8> amber {0xff17110e, 0xff271f1a, 0xff392c24, 0xff654b36, 0xffffeed5, 0xffd4b89a, 0xffffb659, 0xffed7659};
            constexpr std::array<uint32, 8> glacier {0xffe7f0f2, 0xfffafcfc, 0xffd7e7e9, 0xff98afb4, 0xff132b31, 0xff415d63, 0xff006b79, 0xff63428c};
            auto fields = result.colours();
            for (size_t i = 0; i < fields.size(); ++i) *fields[i] = Colour((index == 1 ? amber : glacier)[i]);
        }
        return result;
    }

    bool save(const File& file)
    {
        XmlElement xml("APflexTheme");
        xml.setAttribute("font", face);
        const auto fields = colours();
        for (size_t i = 0; i < fields.size(); ++i) xml.setAttribute(keys[i], fields[i]->toDisplayString(false));
        return file.getParentDirectory().createDirectory().wasOk() && xml.writeTo(file);
    }

    bool load(const File& file)
    {
        if (!file.existsAsFile() || file.getSize() > 16384) return false;
        auto xml = parseXML(file);
        if (!xml || !xml->hasTagName("APflexTheme")) return false;
        Palette parsed;
        auto fields = parsed.colours();
        for (size_t i = 0; i < fields.size(); ++i)
        {
            auto rgb = xml->getStringAttribute(keys[i]);
            if (rgb.length() != 6 || !rgb.containsOnly("0123456789abcdefABCDEF")) return false;
            *fields[i] = Colour::fromString("ff" + rgb);
        }
        parsed.face = xml->getStringAttribute("font", Font::getDefaultSansSerifFontName());
        *this = parsed;
        return true;
    }

    Font font(float size, bool bold = false)
    {
        return Font(FontOptions(size, bold ? Font::bold : Font::plain).withName(face));
    }

    void caption(Graphics& g, const String& label, Rectangle<int> bounds, float size = 11,
                 Colour colour = Colours::transparentBlack, Justification align = Justification::centredLeft, bool bold = false)
    {
        g.setColour(colour.isTransparent() ? muted : colour);
        g.setFont(font(size, bold));
        g.drawFittedText(label, bounds, align, 1);
    }

    void box(Graphics& g, Rectangle<int> bounds, Colour fill = Colours::transparentBlack, float rounding = 9.f)
    {
        auto rect = bounds.toFloat().reduced(.5f);
        g.setColour(fill.isTransparent() ? panel : fill);
        g.fillRoundedRectangle(rect, rounding);
        g.setColour(line);
        g.drawRoundedRectangle(rect, rounding, 1.f);
    }

};

class Theme final : public LookAndFeel_V4, public Palette
{
public:
    void refreshColours()
    {
        setDefaultSansSerifTypefaceName(face);
        setColour(ListBox::backgroundColourId, panel);
        setColour(ListBox::textColourId, text);
        setColour(TextEditor::backgroundColourId, field);
        setColour(TextEditor::textColourId, text);
        setColour(TextEditor::outlineColourId, line);
        setColour(TextEditor::highlightColourId, violet.withAlpha(.45f));
        setColour(TextEditor::focusedOutlineColourId, cyan);
        setColour(ComboBox::backgroundColourId, field);
        setColour(ComboBox::textColourId, text);
        setColour(ComboBox::outlineColourId, line);
        setColour(ComboBox::arrowColourId, cyan);
        setColour(PopupMenu::backgroundColourId, panel);
        setColour(PopupMenu::textColourId, text);
        setColour(PopupMenu::highlightedBackgroundColourId, violet.withAlpha(.3f).overlaidWith(field.withAlpha(.16f)));
        setColour(PopupMenu::highlightedTextColourId, text);
        setColour(Slider::textBoxTextColourId, text);
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour(Slider::textBoxBackgroundColourId, panel);
        setColour(Slider::textBoxHighlightColourId, violet.withAlpha(.38f));
        setColour(TextButton::textColourOffId, text);
        setColour(TextButton::textColourOnId, cyan);
        setColour(Label::textColourId, text);
        setColour(TooltipWindow::textColourId, text);
        setColour(TooltipWindow::backgroundColourId, panel);
        setColour(TooltipWindow::outlineColourId, violet);
        setColour(AlertWindow::backgroundColourId, panel);
        setColour(AlertWindow::textColourId, text);
        setColour(AlertWindow::outlineColourId, line);
    }

    Font getTextButtonFont(TextButton&, int buttonHeight) override { return font(buttonHeight < 26 ? 12.f : 13.f, true); }
    Font getComboBoxFont(ComboBox&) override { return font(12.f); }
    Font getPopupMenuFont() override { return font(14.f); }

    void drawComboBox(Graphics& g, int width, int height, bool down, int buttonX, int buttonY,
                      int buttonW, int buttonH, ComboBox& combo) override
    {
        if (!static_cast<bool>(combo.getProperties()["noArrow"]))
        {
            LookAndFeel_V4::drawComboBox(g, width, height, down, buttonX, buttonY, buttonW, buttonH, combo);
            return;
        }
        g.setColour(field);
        g.fillRoundedRectangle(0.f, 0.f, static_cast<float>(width), static_cast<float>(height), 4.f);
        g.setColour(line);
        g.drawRoundedRectangle(.5f, .5f, static_cast<float>(width) - 1.f, static_cast<float>(height) - 1.f, 4.f, 1.f);
    }

    void positionComboBoxText(ComboBox& box, Label& label) override
    {
        const auto margin = static_cast<bool>(box.getProperties()["noArrow"]) ? 2 : 23;
        label.setBounds(1, 1, box.getWidth() - margin, box.getHeight() - 2);
        label.setBorderSize({0, 4, 0, 2});
        label.setFont(getComboBoxFont(box));
    }

    void drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        const auto state = b.getToggleState();
        auto color = state ? cyan.withAlpha(.17f).overlaidWith(field.withAlpha(.38f)) : field;
        if (over) color = color.brighter(.19f);
        if (down) color = color.brighter(.16f);
        auto r = b.getLocalBounds().toFloat().reduced(.5f);
        g.setColour(color);
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(state ? cyan.withAlpha(.64f) : line);
        g.drawRoundedRectangle(r, 5.f, 1.f);
    }

    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float from, float to, Slider&) override
    {
        const auto size = jmin(w, h) * .9f;
        const auto r = size * .5f;
        Point<float> centre(static_cast<float>(x) + w * .5f, static_cast<float>(y) + h * .5f);
        const auto angle = from + pos * (to - from);
        Path track, current;
        track.addCentredArc(centre.x, centre.y, r, r, 0, from, to, true);
        current.addCentredArc(centre.x, centre.y, r, r, 0, from, angle, true);
        g.setColour(line.brighter(.22f));
        g.strokePath(track, PathStrokeType(2.f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setGradientFill(ColourGradient(violet, centre.translated(-r, r), cyan, centre.translated(r, -r), false));
        g.strokePath(current, PathStrokeType(2.5f, PathStrokeType::curved, PathStrokeType::rounded));
        const auto dial = Rectangle<float>(0.f, 0.f, size - 9.f, size - 9.f).withCentre(centre);
        g.setGradientFill(ColourGradient(field.brighter(.23f), dial.getTopLeft(), background, dial.getBottomRight(), false));
        g.fillEllipse(dial);
        g.setColour(line);
        g.drawEllipse(dial, 1.f);
        const auto end = centre.getPointOnCircumference(r - 7.f, angle);
        const auto start = centre.getPointOnCircumference(r * .34f, angle);
        g.setColour(text);
        g.drawLine({start, end}, 1.8f);
    }

    Label* createSliderTextBox(Slider& s) override
    {
        auto* label = LookAndFeel_V4::createSliderTextBox(s);
        label->setFont(font(11.f));
        return label;
    }
};

inline Palette& appearance(Component& component) { return static_cast<Theme&>(component.getLookAndFeel()); }

class ThemeEditor final : public Component
{
public:
    ThemeEditor(Palette palette, std::function<void(const Palette&)> apply)
        : draft(std::move(palette))
    {
        setSize(396, 232);
        const auto colours = draft.colours();
        for (size_t i = 0; i < colours.size(); ++i)
        {
            const int x = 8 + static_cast<int>(i / 4) * 191;
            const int y = 8 + static_cast<int>(i % 4) * 32;
            auto& label = labels[i];
            label.setText(Palette::keys[i], dontSendNotification);
            label.setBounds(x, y, 86, 26);
            addAndMakeVisible(label);
            auto& input = inputs[i];
            input.setBounds(x + 88, y, 90, 26);
            input.setTitle(Palette::keys[i]);
            input.setInputRestrictions(6, "0123456789ABCDEFabcdef");
            input.setText(colours[i]->toDisplayString(false));
            addAndMakeVisible(input);
        }
        fontLabel.setText("Typeface", dontSendNotification);
        fontLabel.setBounds(8,146,88,28);
        addAndMakeVisible(fontLabel);
        auto names = Font::findAllTypefaceNames();
        names.insert(0, Font::getDefaultSansSerifFontName());
        fonts.addItemList(names,1);
        fonts.setText(draft.face,dontSendNotification);
        fonts.setBounds(98,146,284,28);
        addAndMakeVisible(fonts);
        save.setBounds(274,189,108,30);
        addAndMakeVisible(save);
        save.onClick = [this, apply = std::move(apply)]
        {
            auto dest = draft.colours();
            for (size_t i = 0; i < dest.size(); ++i)
            {
                const auto rgb = inputs[i].getText();
                if (rgb.length() != 6) { inputs[i].grabKeyboardFocus(); return; }
                *dest[i]=Colour::fromString("ff" + rgb);
            }
            draft.face = fonts.getText();
            apply(draft);
            if (auto* popup = findParentComponentOfClass<CallOutBox>()) popup->dismiss();
        };
    }
private:
    Palette draft;
    std::array<Label, 8> labels;
    std::array<TextEditor, 8> inputs;
    Label fontLabel;
    ComboBox fonts;
    TextButton save{"Apply theme"};
};

}
