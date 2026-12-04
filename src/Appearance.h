// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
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

    inline static constexpr std::array<const char*, 10> factoryNames {
        "AP Midnight", "Studio Amber", "Glacier", "Carbon", "Deep Ocean",
        "Paper", "Daybreak", "Neon District", "Acid Terminal", "Violet Circuit"
    };

    static Palette factory(int index)
    {
        constexpr std::array<std::array<uint32, 8>, factoryNames.size()> values {{
            {0xff090a14, 0xff111224, 0xff1d2038, 0xff2c2e4c, 0xffe6e7f5, 0xff9ca3c4, 0xff22ddfa, 0xff9a78ff},
            {0xff17110e, 0xff271f1a, 0xff392c24, 0xff654b36, 0xffffeed5, 0xffd4b89a, 0xffffb659, 0xffed7659},
            {0xffe7f0f2, 0xfffafcfc, 0xffd7e7e9, 0xff98afb4, 0xff132b31, 0xff415d63, 0xff006b79, 0xff63428c},
            {0xff141619, 0xff212429, 0xff2c3037, 0xff4c535e, 0xfff0f2f6, 0xffaeb7c4, 0xff81c7ff, 0xffa5a9ff},
            {0xff071923, 0xff0f2530, 0xff173744, 0xff345766, 0xffe1f4f4, 0xffa2bfc5, 0xff4cdbcb, 0xffff996c},
            {0xfff1ede4, 0xfffffdf7, 0xffe8e2d6, 0xffb6ab98, 0xff252521, 0xff565045, 0xff005e66, 0xff8a3d32},
            {0xffedf0fa, 0xfffcfbff, 0xffe5e9f6, 0xffa5abc6, 0xff242943, 0xff4b5476, 0xff234eb3, 0xff8f3985},
            {0xff140819, 0xff211126, 0xff35183d, 0xff633769, 0xffffeaff, 0xffd5a5d7, 0xff58f5ff, 0xffff55bd},
            {0xff10140b, 0xff1a2112, 0xff2c341c, 0xff525c31, 0xfff3ffda, 0xffb6c397, 0xffd5ff38, 0xffff8c57},
            {0xff110c25, 0xff1d163a, 0xff30204e, 0xff574076, 0xfff4eaff, 0xffc9b3eb, 0xffffb749, 0xffb486ff}
        }};
        Palette result;
        if (isPositiveAndBelow(index, static_cast<int>(values.size())))
        {
            auto fields = result.colours();
            for (size_t i = 0; i < fields.size(); ++i)
                *fields[i] = Colour(values[static_cast<size_t>(index)][i]);
        }
        return result;
    }

    static float luminance(Colour colour)
    {
        const auto linear = [](float channel)
        {
            return channel <= .04045f ? channel / 12.92f : std::pow((channel + .055f) / 1.055f, 2.4f);
        };
        return .2126f * linear(colour.getFloatRed()) + .7152f * linear(colour.getFloatGreen())
             + .0722f * linear(colour.getFloatBlue());
    }

    static Colour readable(Colour preferred, Colour surface)
    {
        constexpr float minimumContrast = 4.5f;
        const auto base = luminance(surface) + .05f;
        const auto contrast = [base](Colour colour)
        {
            const auto ink = luminance(colour) + .05f;
            return std::max(base, ink) / std::min(base, ink);
        };
        if (contrast(preferred) >= minimumContrast)
            return preferred;
        const auto endpoint = base * base >= .05f * 1.05f ? Colours::black : Colours::white;
        float low = 0.f, high = 1.f;
        for (int i = 0; i < 9; ++i)
        {
            const auto midpoint = .5f * (low + high);
            if (contrast(preferred.interpolatedWith(endpoint, midpoint)) < minimumContrast)
                low = midpoint;
            else
                high = midpoint;
        }
        return preferred.interpolatedWith(endpoint, high);
    }

    Colour selection(Colour surface) const { return surface.interpolatedWith(violet, .33f); }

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
                 Colour colour = Colours::transparentBlack, Justification align = Justification::centredLeft, bool bold = false,
                 Colour surface = Colours::transparentBlack)
    {
        g.setColour(readable(colour.isTransparent() ? muted : colour, surface.isTransparent() ? panel : surface));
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
        const auto panelText = readable(text, panel);
        const auto fieldText = readable(text, field);
        const auto highlightedField = selection(field);
        const auto highlightedPanel = selection(panel);
        setColour(ListBox::backgroundColourId, panel);
        setColour(ListBox::textColourId, panelText);
        setColour(TextEditor::backgroundColourId, field);
        setColour(TextEditor::textColourId, fieldText);
        setColour(TextEditor::outlineColourId, line);
        setColour(TextEditor::highlightColourId, highlightedField);
        setColour(TextEditor::highlightedTextColourId, readable(text, highlightedField));
        setColour(TextEditor::focusedOutlineColourId, readable(cyan, field));
        setColour(CaretComponent::caretColourId, fieldText);
        setColour(ComboBox::backgroundColourId, field);
        setColour(ComboBox::textColourId, fieldText);
        setColour(ComboBox::outlineColourId, line);
        setColour(ComboBox::arrowColourId, readable(cyan, field));
        setColour(PopupMenu::backgroundColourId, panel);
        setColour(PopupMenu::textColourId, panelText);
        setColour(PopupMenu::highlightedBackgroundColourId, highlightedPanel);
        setColour(PopupMenu::highlightedTextColourId, readable(text, highlightedPanel));
        setColour(Slider::textBoxTextColourId, panelText);
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour(Slider::textBoxBackgroundColourId, panel);
        setColour(Slider::textBoxHighlightColourId, highlightedPanel);
        setColour(TextButton::textColourOffId, text);
        setColour(TextButton::textColourOnId, cyan);
        setColour(Label::textColourId, panelText);
        setColour(TooltipWindow::textColourId, panelText);
        setColour(TooltipWindow::backgroundColourId, panel);
        setColour(TooltipWindow::outlineColourId, violet);
        setColour(AlertWindow::backgroundColourId, panel);
        setColour(AlertWindow::textColourId, panelText);
        setColour(AlertWindow::outlineColourId, line);
        setColour(ColourSelector::backgroundColourId, panel);
        setColour(ColourSelector::labelTextColourId, panelText);
    }

    Font getTextButtonFont(TextButton&, int buttonHeight) override { return font(buttonHeight < 26 ? 12.f : 13.f, true); }
    Font getComboBoxFont(ComboBox&) override { return font(12.f); }
    Font getPopupMenuFont() override { return font(14.f); }

    void drawCallOutBoxBackground(CallOutBox&, Graphics& g, const Path& outline, Image&) override
    {
        DropShadow(Colours::black.withAlpha(.25f), 5, {0, 2}).drawForPath(g, outline);
        g.setColour(panel);
        g.fillPath(outline);
        g.setColour(line);
        g.strokePath(outline, PathStrokeType(1.f));
    }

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

    Colour buttonFill(bool active, bool hovered, bool pressed) const
    {
        auto fill = active ? field.interpolatedWith(cyan, .18f) : field;
        const auto hoverTone = luminance(fill) < .3f ? Colours::white : Colours::black;
        if (hovered || pressed)
            fill = fill.interpolatedWith(hoverTone, pressed ? .16f : .09f);
        return fill;
    }

    void drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        const auto state = b.getToggleState();
        const auto color = buttonFill(state, over, down);
        auto r = b.getLocalBounds().toFloat().reduced(.5f);
        g.setColour(color);
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(b.hasKeyboardFocus(false) ? readable(cyan, color) : state ? cyan.withAlpha(.64f) : line);
        g.drawRoundedRectangle(r, 5.f, 1.f);
    }

    void drawButtonText(Graphics& g, TextButton& button, bool hovered, bool pressed) override
    {
        const auto active = button.getToggleState();
        const auto preferred = button.isEnabled()
            ? button.findColour(active ? TextButton::textColourOnId : TextButton::textColourOffId) : muted;
        const auto direction = static_cast<int>(button.getProperties()["apflexArrow"]);
        if (direction != 0)
        {
            const auto centre = button.getLocalBounds().toFloat().getCentre();
            Path arrow;
            arrow.startNewSubPath(centre.x - direction * 2.f, centre.y - 5.f);
            arrow.lineTo(centre.x + direction * 3.f, centre.y);
            arrow.lineTo(centre.x - direction * 2.f, centre.y + 5.f);
            g.setColour(readable(preferred, buttonFill(active, hovered, pressed)));
            g.strokePath(arrow, PathStrokeType(1.8f, PathStrokeType::curved, PathStrokeType::rounded));
            return;
        }
        caption(g, button.getButtonText(), button.getLocalBounds().reduced(4, 1),
                button.getHeight() < 26 ? 12.f : 13.f, preferred, Justification::centred, true,
                buttonFill(active, hovered, pressed));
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
        g.setColour(readable(text, field.interpolatedWith(background, .5f)));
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

class ThemeTextEditor : public TextEditor
{
public:
    void lookAndFeelChanged() override
    {
        TextEditor::lookAndFeelChanged();
        if (auto* theme = dynamic_cast<Theme*>(&getLookAndFeel()))
        {
            applyColourToAllText(theme->findColour(textColourId), false);
            applyFontToAllText(theme->font(13.f));
        }
    }
};

class ThemeEditor final : public Component, private ChangeListener
{
public:
    ThemeEditor(Palette palette, std::function<void(const Palette&)> apply)
        : original(std::move(palette)), draft(original)
    {
        setTitle("Edit appearance");
        setSize(510, 358);
        const auto names = std::array<const char*, 8> {
            "Background", "Panels", "Controls", "Outlines", "Main text", "Captions", "Accent", "Secondary"
        };
        for (size_t i = 0; i < roles.size(); ++i)
        {
            auto& role = roles[i];
            role.setButtonText(names[i]);
            role.setBounds(12, 31 + static_cast<int>(i) * 28, 168, 24);
            role.onClick = [this, i] { selectRole(i); };
            addAndMakeVisible(role);
        }

        picker.setTitle("Colour picker");
        picker.setBounds(185, 29, 313, 153);
        picker.addChangeListener(this);
        addAndMakeVisible(picker);

        hex.setTitle("Hex colour");
        hex.setInputRestrictions(7, "#0123456789ABCDEFabcdef");
        hex.setBounds(408, 190, 90, 27);
        hex.onTextChange = [this]
        {
            const auto rgb = hex.getText().trim().trimCharactersAtStart("#");
            const auto valid = rgb.length() == 6 && rgb.containsOnly("0123456789abcdefABCDEF");
            applyButton.setEnabled(valid);
            if (!valid)
                return;
            const auto colour = Colour::fromString("ff" + rgb);
            picker.setCurrentColour(colour, dontSendNotification);
            updateColour(colour);
        };
        addAndMakeVisible(hex);

        auto namesOfFonts = Font::findAllTypefaceNames();
        namesOfFonts.insert(0, Font::getDefaultSansSerifFontName());
        fonts.addItemList(namesOfFonts, 1);
        fonts.setText(draft.face, dontSendNotification);
        fonts.setTitle("Typeface");
        fonts.setBounds(185, 301, 313, 25);
        fonts.onChange = [this]
        {
            draft.face = fonts.getText();
            repaint();
        };
        addAndMakeVisible(fonts);

        reset.setBounds(12, 328, 102, 25);
        cancel.setBounds(292, 328, 94, 25);
        applyButton.setBounds(394, 328, 104, 25);
        addAndMakeVisible(reset);
        addAndMakeVisible(cancel);
        addAndMakeVisible(applyButton);
        reset.onClick = [this]
        {
            draft = original;
            fonts.setText(draft.face, dontSendNotification);
            selectRole(selected);
        };
        cancel.onClick = [this] { close(); };
        applyButton.onClick = [this, apply = std::move(apply)]
        {
            updateColour(picker.getCurrentColour());
            apply(draft);
            close();
        };
        selectRole(0);
    }

    ~ThemeEditor() override { picker.removeChangeListener(this); }

    void paint(Graphics& g) override
    {
        auto& current = appearance(*this);
        current.box(g, getLocalBounds(), current.panel, 8.f);
        current.caption(g, "Edit appearance", {12, 7, 240, 24}, 16.f, current.text, Justification::centredLeft, true);
        current.caption(g, "Hex colour", {185, 190, 130, 27});
        current.caption(g, "Typeface", {12, 301, 144, 25});
        current.caption(g, "Text adjusts automatically for contrast", {185, 278, 313, 20});

        draft.box(g, {185, 220, 313, 57}, draft.background, 6.f);
        draft.box(g, {193, 228, 297, 41}, draft.panel, 5.f);
        draft.caption(g, "Filter Cutoff", {205, 229, 145, 22}, 14.f, draft.text, Justification::centredLeft, true);
        draft.caption(g, "Preview", {205, 250, 145, 16}, 11.f, draft.muted);
        draft.box(g, {377, 237, 100, 25}, draft.field, 4.f);
        draft.caption(g, "1.28 kHz", {377, 237, 100, 25}, 13.f, draft.cyan,
                      Justification::centred, true, draft.field);
    }

    void paintOverChildren(Graphics& g) override
    {
        const auto colours = draft.colours();
        for (size_t i = 0; i < colours.size(); ++i)
        {
            const Rectangle<float> swatch(161.f, 35.f + static_cast<float>(i) * 28.f, 17.f, 17.f);
            g.setColour(*colours[i]);
            g.fillRoundedRectangle(swatch, 3.f);
            g.setColour(appearance(*this).line);
            g.drawRoundedRectangle(swatch, 3.f, 1.f);
        }
    }

private:
    void selectRole(size_t index)
    {
        selected = index;
        for (size_t i = 0; i < roles.size(); ++i)
            roles[i].setToggleState(i == index, dontSendNotification);
        const auto colour = *draft.colours()[selected];
        picker.setCurrentColour(colour, dontSendNotification);
        hex.setText("#" + colour.toDisplayString(false), false);
        applyButton.setEnabled(true);
        repaint();
    }

    void updateColour(Colour colour)
    {
        *draft.colours()[selected] = colour;
        repaint();
    }

    void changeListenerCallback(ChangeBroadcaster*) override
    {
        const auto colour = picker.getCurrentColour();
        updateColour(colour);
        hex.setText("#" + colour.toDisplayString(false), false);
        applyButton.setEnabled(true);
    }

    void close() { if (auto* popup = findParentComponentOfClass<CallOutBox>()) popup->dismiss(); }

    Palette original, draft;
    size_t selected = 0;
    std::array<TextButton, 8> roles;
    ColourSelector picker {ColourSelector::showColourspace, 0, 5};
    ThemeTextEditor hex;
    ComboBox fonts;
    TextButton reset {"Reset edits"}, cancel {"Cancel"}, applyButton {"Apply theme"};
};

}
