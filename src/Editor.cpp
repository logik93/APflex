// SPDX-License-Identifier: AGPL-3.0-only
#include "Editor.h"
#include "ReferenceControls.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace apflex
{
namespace
{
using namespace juce;
constexpr int width = 1140, height = 1000;
const Colour background(0xff090a14), panel(0xff111224), field(0xff1d2038);
const Colour line(0xff2c2e4c), text(0xffe6e7f5), muted(0xff9ca3c4);
const Colour cyan(0xff22ddfa), violet(0xff9a78ff);
const std::array<Colour, destinationCount> routeColors {cyan, Colour(0xffed82db), violet};

Font font(float size, bool bold = false)
{
    return Font(FontOptions(size, bold ? Font::bold : Font::plain));
}

void caption(Graphics& g, const String& label, Rectangle<int> bounds, float size = 11,
             Colour colour = muted, Justification align = Justification::centredLeft, bool bold = false)
{
    g.setColour(colour);
    g.setFont(font(size, bold));
    g.drawFittedText(label, bounds, align, 1);
}

void box(Graphics& g, Rectangle<int> bounds, Colour fill = panel, float rounding = 9.f)
{
    auto rect = bounds.toFloat().reduced(.5f);
    g.setColour(fill);
    g.fillRoundedRectangle(rect, rounding);
    g.setColour(line);
    g.drawRoundedRectangle(rect, rounding, 1.f);
}

class Theme final : public LookAndFeel_V4
{
public:
    Theme()
    {
        setColour(ComboBox::backgroundColourId, field);
        setColour(ComboBox::textColourId, text);
        setColour(ComboBox::outlineColourId, line);
        setColour(ComboBox::arrowColourId, cyan);
        setColour(PopupMenu::backgroundColourId, panel);
        setColour(PopupMenu::textColourId, text);
        setColour(PopupMenu::highlightedBackgroundColourId, violet.withAlpha(.3f).overlaidWith(field.withAlpha(.16f)));
        setColour(PopupMenu::highlightedTextColourId, Colours::white);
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

template <typename Widget>
class ContextWidget : public Widget
{
public:
    std::function<void()> context;
    void mouseDown(const MouseEvent& event) override
    {
        if (event.mods.isPopupMenu() && context)
            context();
        else
            Widget::mouseDown(event);
    }
};

class ControlView final : public Component
{
public:
    using Attachment = AudioProcessorValueTreeState;
    using MenuCallback = std::function<void(Component&, Param)>;

    ControlView(Processor& p, Param id, String label, MenuCallback menu)
        : title(std::move(label)), controlId(id)
    {
        auto& state = p.controls();
        const auto& spec = specs[id];
        const auto parameterId = String(spec.id);
        if (spec.choices == "Off|On" || id == panSync || id == modSync || id == delaySync)
        {
            button.setButtonText(title);
            button.setClickingTogglesState(true);
            buttonAttachment = std::make_unique<Attachment::ButtonAttachment>(state, parameterId, button);
            bind(button, menu);
        }
        else if (!spec.choices.empty())
        {
            const auto choices = StringArray::fromTokens(String(spec.choices.data()), "|", "");
            if (id == filterType)
            {
                constexpr std::array<int, 33> order {0, 3, 1, 4, 2, 5, 11, 6, 7, 8, 10, 9, 12, 13, 14,
                                                    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
                for (auto index : order) combo.addItem(choices[index], index + 1);
                combo.setTextWhenNothingSelected("—");
            }
            else
                combo.addItemList(choices, 1);
            combo.setJustificationType(Justification::centredLeft);
            if (id == filterType)
            {
                choiceAttachment = std::make_unique<ParameterAttachment>(p.parameter(id), [this](float value)
                {
                    combo.setSelectedId(roundToInt(value) + 1, dontSendNotification);
                }, nullptr);
                combo.onChange = [this]
                {
                    if (combo.getSelectedId() > 0)
                        choiceAttachment->setValueAsCompleteGesture(static_cast<float>(combo.getSelectedId() - 1));
                };
                choiceAttachment->sendInitialUpdate();
            }
            else
                comboAttachment = std::make_unique<Attachment::ComboBoxAttachment>(state, parameterId, combo);
            bind(combo, menu);
            if (id == panSource || id == modSource)
            {
                combo.setVisible(false);
                for (int i = 0; i < 2; ++i)
                {
                    auto& source = sourceButtons[i];
                    source.setButtonText(i == 0 ? "LFO" : "SEQ");
                    source.onClick = [this, i] { combo.setSelectedId(i + (controlId == modSource ? 2 : 1)); };
                    bind(source, menu);
                }
            }
            if (id == filterType || id == panShape || id == modShape)
            {
                combo.getProperties().set("noArrow", true);
                combo.setJustificationType(Justification::centred);
                const auto step = [this](int direction)
                {
                    const auto count = combo.getNumItems();
                    combo.setSelectedItemIndex((combo.getSelectedItemIndex() + count + direction) % count);
                };
                previous.setButtonText("<");
                next.setButtonText(">");
                previous.setTooltip("Previous " + title.toLowerCase());
                next.setTooltip("Next " + title.toLowerCase());
                previous.onClick = [step] { step(-1); };
                next.onClick = [step] { step(1); };
                addAndMakeVisible(previous);
                addAndMakeVisible(next);
            }
        }
        else
        {
            slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle(Slider::NoTextBox, true, 0, 0);
            slider.setColour(Slider::textBoxOutlineColourId, line);
            slider.setColour(Slider::textBoxBackgroundColourId, panel);
            slider.setRotaryParameters(3.8f, 8.77f, true);
            slider.setRange(0.0, 1.0);
            slider.setDoubleClickReturnValue(true, reference::toPosition(id, spec.initial));
            slider.setPopupMenuEnabled(false);
            slider.setVelocityModeParameters(.8, 1, 0.0, true, ModifierKeys::shiftModifier);
            dialAttachment = std::make_unique<ParameterAttachment>(p.parameter(id), [this](float value)
            {
                if (!writingDial)
                    slider.setValue(reference::toPosition(controlId, value, static_cast<float>(slider.getValue())), dontSendNotification);
            }, nullptr);
            slider.onDragStart = [this] { draggingDial = true; dialAttachment->beginGesture(); };
            slider.onDragEnd = [this] { dialAttachment->endGesture(); draggingDial = false; };
            slider.onValueChange = [this]
            {
                writingDial = true;
                const auto value = reference::fromPosition(controlId, static_cast<float>(slider.getValue()));
                if (draggingDial) dialAttachment->setValueAsPartOfGesture(value);
                else dialAttachment->setValueAsCompleteGesture(value);
                writingDial = false;
            };
            dialAttachment->sendInitialUpdate();
            bind(slider, menu);
        }
        setName(spec.name);
    }

    void paint(Graphics& g) override
    {
        if (!buttonAttachment && title.isNotEmpty())
            caption(g, title, dialAttachment ? getLocalBounds().removeFromBottom(15) : getLocalBounds().removeFromTop(15), 11.f, muted,
                    dialAttachment ? Justification::centred : Justification::centredLeft, true);
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        if (buttonAttachment) button.setBounds(bounds);
        if (controlId == panSource || controlId == modSource)
        {
            for (int i = 0; i < 2; ++i)
                sourceButtons[i].setBounds(0, i * 40, getWidth(), 32);
        }
        else if (comboAttachment || choiceAttachment)
        {
            auto row = title.isEmpty() ? bounds : bounds.withTrimmedTop(15);
            if (next.isVisible())
            {
                next.setBounds(row.removeFromRight(17));
                row.removeFromRight(2);
                previous.setBounds(row.removeFromLeft(17));
                row.removeFromLeft(2);
            }
            combo.setBounds(row);
        }
        if (dialAttachment) slider.setBounds(bounds.withTrimmedBottom(15));
    }

    void refreshSource()
    {
        for (int i = 0; i < 2; ++i)
            sourceButtons[i].setToggleState(combo.getSelectedId() == i + (controlId == modSource ? 2 : 1), dontSendNotification);
    }

    void setCircular(bool enabled)
    {
        if (dialAttachment)
            slider.setSliderStyle(enabled ? Slider::Rotary : Slider::RotaryHorizontalVerticalDrag);
    }

    ContextWidget<TextButton> button;

private:
    template <typename Widget>
    void bind(ContextWidget<Widget>& item, const MenuCallback& menu)
    {
        item.context = [this, &item, menu] { menu(item, controlId); };
        item.setTooltip(String(specs[controlId].name) + " / Right-click for MIDI");
        item.setName(specs[controlId].name);
        addAndMakeVisible(item);
    }

    String title;
    Param controlId;
    ContextWidget<ComboBox> combo;
    TextButton previous, next;
    std::array<ContextWidget<TextButton>, 2> sourceButtons;
    ContextWidget<Slider> slider;
    std::unique_ptr<Attachment::ButtonAttachment> buttonAttachment;
    std::unique_ptr<Attachment::ComboBoxAttachment> comboAttachment;
    std::unique_ptr<ParameterAttachment> choiceAttachment;
    std::unique_ptr<ParameterAttachment> dialAttachment;
    bool writingDial = false, draggingDial = false;
};

class RhythmDial final : public Component
{
public:
    RhythmDial(Processor& p, Param division, Param feel, String name)
        : processor(p), divisionParameter(division), feelParameter(feel), title(std::move(name))
    {
        dial.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        dial.setTextBoxStyle(Slider::NoTextBox, true, 0, 0);
        const auto minimumDivision = division == length ? 2.f : 1.f;
        dial.setRange(0, (specs[division].maximum - minimumDivision + 1) * 3 - 1, 1);
        dial.setRotaryParameters(3.8f, 8.77f, true);
        dial.textFromValueFunction = [this](double position)
        {
            const auto index = static_cast<int>(position);
            const auto note = static_cast<int>(specs[divisionParameter].maximum) - index / 3;
            const auto label = processor.parameter(divisionParameter).getText(
                processor.parameter(divisionParameter).convertTo0to1(static_cast<float>(note)), 16);
            return label + (index % 3 == 0 ? "*" : index % 3 == 2 ? "T" : "");
        };
        dial.onValueChange = [this]
        {
            constexpr std::array<float, 3> feels {2, 0, 1};
            const auto index = roundToInt(dial.getValue());
            processor.set(divisionParameter, specs[divisionParameter].maximum - static_cast<float>(index / 3));
            processor.set(feelParameter, feels[index % 3] + (feelParameter == delayRightFeel ? 1.f : 0.f));
        };
        dial.setTooltip("Dotted (*), straight, and triplet (T) timing");
        addAndMakeVisible(dial);
        refresh();
    }

    void setCircular(bool enabled)
    {
        dial.setSliderStyle(enabled ? Slider::Rotary : Slider::RotaryHorizontalVerticalDrag);
    }

    String readout() { return title + "  " + dial.getTextFromValue(dial.getValue()); }

    void refresh()
    {
        const auto division = roundToInt(processor.get(divisionParameter));
        auto feel = roundToInt(processor.get(feelParameter));
        if (feelParameter == delayRightFeel)
            feel = feel == 0 ? roundToInt(processor.get(delayFeel)) : feel - 1;
        constexpr std::array<int, 3> positions {1, 2, 0};
        dial.setValue((specs[divisionParameter].maximum - static_cast<float>(division)) * 3.f + positions[feel], dontSendNotification);
    }

    void paint(Graphics& g) override
    {
        caption(g, title, getLocalBounds().removeFromBottom(15), 11.f, muted, Justification::centred, true);
    }
    void resized() override { dial.setBounds(getLocalBounds().withTrimmedBottom(15)); }

private:
    Processor& processor;
    Param divisionParameter, feelParameter;
    String title;
    Slider dial;
};

class StepGrid final : public Component, public TooltipClient
{
public:
    StepGrid(Processor& p, int& selected) : processor(p), selection(selected)
    {
        setName("Step sequencer");
    }

    String getTooltip() override
    {
        return "Drag to draw steps. Right-click to clear. Click a tie below a step to link it to the next.";
    }

    void paint(Graphics& g) override
    {
        const auto current = processor.readPattern(selection);
        const auto blockWidth = getWidth() / static_cast<float>(stepCount);
        constexpr float top = 18.f, bottom = 116.f;
        g.setColour(background);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.f);

        std::array<int, destinationCount> playing;
        for (int route = 0; route < destinationCount; ++route)
        {
            const auto d = static_cast<Destination>(route);
            playing[route] = processor.playingPattern(d) == selection ? processor.playingStep(d) : -1;
        }

        for (int step = 0; step < stepCount; ++step)
        {
            const auto x = static_cast<float>(step) * blockWidth;
            auto column = Rectangle<float>(x + 1.f, top, blockWidth - 2.f, bottom - top);
            g.setColour(step / 4 % 2 == 0 ? field.withAlpha(.45f) : panel);
            g.fillRect(column);
            for (float y : {top, 42.f, 67.f, 92.f, bottom})
            {
                g.setColour(line.withAlpha(.8f));
                g.fillRect(column.getX(), y, column.getWidth(), .65f);
            }

            for (int route = 0; route < destinationCount; ++route)
                if (playing[route] == step)
                {
                    g.setColour(routeColors[route].withAlpha(.28f));
                    g.fillRect(column);
                    g.setColour(routeColors[route]);
                    g.fillRect(x + 2.f + route * (blockWidth - 4.f) / 3.f, top, (blockWidth - 7.f) / 3.f, 2.f);
                }

            const auto level = current.velocity ? current.levels[step] : (current.levels[step] > 0.f ? 1.f : 0.f);
            for (float y = top + 1.f; y < bottom; y += 4.f)
            {
                g.setColour(y >= bottom - level * (bottom - top) ? violet : line.withAlpha(.45f));
                g.fillRect(column.getX() + 2.f, y, column.getWidth() - 4.f, 1.5f);
            }

            caption(g, String(step + 1).paddedLeft('0', 2), Rectangle<float>(x, 0.f, blockWidth, 16.f).toNearestInt(),
                    10.f, step % 4 == 0 ? text : muted, Justification::centred);
            const auto tie = Rectangle<float>(x + 5.f, 123.f, blockWidth - 10.f, 17.f);
            box(g, tie.toNearestInt(), current.ties[step] ? violet.withAlpha(.28f) : panel, 4.f);
            g.setColour(current.ties[step] ? violet.brighter(.6f) : muted.withAlpha(.46f));
            g.drawLine(tie.getCentreX() - 5.f, tie.getCentreY(), tie.getCentreX() + 5.f, tie.getCentreY(), 1.3f);
        }
    }

    void mouseDown(const MouseEvent& e) override
    {
        const auto step = stepAt(e.x);
        if (e.y >= 119)
        {
            const auto previously = processor.readPattern(selection).ties[step];
            processor.setTie(selection, step, !e.mods.isPopupMenu() && !previously);
            return;
        }
        if (e.y < 17)
            return;
        dragging = true;
        firstPublish.fill(false);
        editPattern = selection;
        const auto pattern = processor.readPattern(selection);
        continuous = pattern.velocity;
        binaryValue = pattern.levels[step] <= 0.f || (e.mods.isShiftDown() && !e.mods.isPopupMenu());
        edit(e);
    }

    void mouseDrag(const MouseEvent& e) override { if (dragging) edit(e); }

    void mouseUp(const MouseEvent&) override
    {
        if (dragging)
            for (int step = 0; step < stepCount; ++step)
                if (firstPublish[step])
                    processor.stepControl(editPattern, step).endChangeGesture();
        dragging = false;
    }

private:
    int stepAt(int x) const { return jlimit(0, stepCount - 1, x * stepCount / getWidth()); }
    void edit(const MouseEvent& e)
    {
        const auto step = stepAt(e.x);
        auto& parameter = processor.stepControl(editPattern, step);
        if (!firstPublish[step])
        {
            parameter.beginChangeGesture();
            firstPublish[step] = true;
        }
        const auto value = continuous ? jlimit(0.f, 1.f, (116.f - static_cast<float>(e.y)) / 98.f)
                                      : (binaryValue ? 1.f : 0.f);
        parameter.setValueNotifyingHost(e.mods.isPopupMenu() ? 0.f : value);
        repaint();
    }

    Processor& processor;
    int& selection;
    int editPattern = 0;
    bool dragging = false, continuous = true, binaryValue = true;
    std::array<bool, stepCount> firstPublish {};
};

class XYPad final : public Component, public TooltipClient
{
public:
    explicit XYPad(Processor& p) : processor(p) { setName("XY performance pad"); }
    String getTooltip() override { return "Drag to perform. Right-click to map MIDI to either axis."; }
    std::function<void(Component&, Param, Param)> context;

    void paint(Graphics& g) override
    {
        box(g, getLocalBounds(), background, 7.f);
        const auto r = getLocalBounds().toFloat().reduced(11.f);
        for (int i = 0; i <= 8; ++i)
        {
            const auto t = static_cast<float>(i) / 8.f;
            const auto x = r.getX() + r.getWidth() * t, y = r.getY() + r.getHeight() * t;
            g.setColour(i == 4 ? line.brighter(.3f) : line.withAlpha(.56f));
            g.drawVerticalLine(roundToInt(x), r.getY(), r.getBottom());
            g.drawHorizontalLine(roundToInt(y), r.getX(), r.getRight());
        }

        const Point<float> point(r.getX() + r.getWidth() * processor.parameter(processor.axis(0)).getValue(),
                                 r.getBottom() - r.getHeight() * processor.parameter(processor.axis(1)).getValue());
        g.setColour(violet.withAlpha(.55f));
        g.drawVerticalLine(roundToInt(point.x), r.getY(), r.getBottom());
        g.setColour(cyan.withAlpha(.55f));
        g.drawHorizontalLine(roundToInt(point.y), r.getX(), r.getRight());
        g.setGradientFill(ColourGradient(cyan.withAlpha(.55f), point, cyan.withAlpha(0.f), point.translated(0.f, 22.f), true));
        g.fillEllipse(Rectangle<float>(44.f, 44.f).withCentre(point));
        g.setColour(cyan);
        g.drawEllipse(Rectangle<float>(16.f, 16.f).withCentre(point), 1.3f);
        g.setColour(text);
        g.fillEllipse(Rectangle<float>(6.f, 6.f).withCentre(point));
    }

    void mouseDown(const MouseEvent& event) override
    {
        const auto x = processor.axis(0), y = processor.axis(1);
        if (event.mods.isPopupMenu())
        {
            if (context) context(*this, x, y);
            return;
        }
        xControl = &processor.parameter(x);
        yControl = x == y ? nullptr : &processor.parameter(y);
        xControl->beginChangeGesture();
        if (yControl) yControl->beginChangeGesture();
        mouseDrag(event);
    }

    void mouseDrag(const MouseEvent& e) override
    {
        const auto r = getLocalBounds().toFloat().reduced(11.f);
        if (xControl) xControl->setValueNotifyingHost(jlimit(0.f, 1.f, (e.position.x - r.getX()) / r.getWidth()));
        if (yControl) yControl->setValueNotifyingHost(jlimit(0.f, 1.f, (r.getBottom() - e.position.y) / r.getHeight()));
        repaint();
    }

    void mouseUp(const MouseEvent&) override
    {
        if (xControl) xControl->endChangeGesture();
        if (yControl) yControl->endChangeGesture();
        xControl = yControl = nullptr;
    }

private:
    Processor& processor;
    RangedAudioParameter* xControl = nullptr;
    RangedAudioParameter* yControl = nullptr;
};

class Meter final : public Component
{
public:
    explicit Meter(Processor& p) : processor(p) { setName("Stereo output peak"); }
    void paint(Graphics& g) override
    {
        box(g, getLocalBounds(), background, 7.f);
        const int top = 12, bottom = getHeight() - 25;
        const auto toY = [&](float db) { return bottom - (bottom - top) * jlimit(0.f, 1.f, (db + 60.f) / 63.f); };
        for (int db : {0, -12, -24, -36, -48, -60})
        {
            const auto y = roundToInt(toY(static_cast<float>(db)));
            g.setColour(line);
            g.drawHorizontalLine(y, 14.f, 76.f);
            caption(g, String(db), {79, y - 7, 23, 14}, 10.f, muted, Justification::centredRight);
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            const auto level = Decibels::gainToDecibels(processor.peak(ch), -60.f);
            const auto colour = level > 0.f ? Colour(0xffff698f) : (ch == 0 ? cyan : violet);
            const auto x = 20.f + 31.f * static_cast<float>(ch);
            for (int y = bottom - 3; y >= top; y -= 5)
            {
                g.setColour(static_cast<float>(y) >= toY(level) ? colour : field);
                g.fillRoundedRectangle(x, static_cast<float>(y), 18.f, 3.f, 1.f);
            }
            caption(g, ch == 0 ? "L" : "R", {roundToInt(x), bottom + 3, 18, 16}, 11.f, muted, Justification::centred);
        }
    }
private:
    Processor& processor;
};
}

class Editor::Surface final : public juce::Component, private juce::Timer
{
public:
    explicit Surface(Processor& p)
        : processor(p), tips(this, 520), grid(p, selection), xy(p), meter(p),
          panClock(p, panDivision, panFeel, "Rate"), modClock(p, modDivision, modFeel, "Rate"),
          leftClock(p, delayLeftDivision, delayFeel, "L Rate"), rightClock(p, delayRightDivision, delayRightFeel, "R Rate"),
          patternClock(p, length, lengthFeel, "Length")
    {
        setLookAndFeel(&theme);
        setSize(width, height);
        addAndMakeVisible(grid);
        addAndMakeVisible(xy);
        addAndMakeVisible(meter);
        grid.setBounds(352, 824, 512, 146);
        xy.setBounds(398, 180, 218, 216);
        meter.setBounds(630, 180, 116, 296);
        for (auto* dial : {&panClock, &modClock, &leftClock, &rightClock, &patternClock})
            addAndMakeVisible(*dial);
        panClock.setBounds(214, 268, 92, 106);
        modClock.setBounds(214, 680, 92, 106);
        leftClock.setBounds(934, 492, 56, 82);
        rightClock.setBounds(934, 590, 56, 82);
        patternClock.setBounds(366, 710, 92, 106);

        initButton(previous, "<", {726, 124, 22, 24}, [this] { stepPreset(-1); });
        initButton(next, ">", {726, 150, 22, 24}, [this] { stepPreset(1); });
        initButton(preset, processor.presetName(), {398, 124, 322, 50}, [this] { presetMenu(); });
        initButton(shuffle, "Randomize", {520, 44, 100, 42}, [this] { processor.randomize(selection); });
        initButton(settings, "Settings", {900, 44, 100, 36}, [this] { settingsMenu(); });
        initButton(about, "About", {1008, 44, 96, 36}, [this] { aboutDialog(); });


        for (int i = 0; i < patternCount; ++i)
        {
            initButton(patterns[i], juce::String(i + 1), {352 + i * 38, 644, 34, 40},
                       [this, i] { selection = i; refresh(); });
            patterns[i].setTooltip("Edit pattern " + juce::String(i + 1));
        }
        for (int d = 0; d < destinationCount; ++d)
        {
            const auto name = std::array<const char*, destinationCount> {"Gate", "Pan", "Filter"}[d];
            initButton(routes[d], name, {(d == gate ? 642 : d == pan ? 572 : 502) - 30, 696, 60, 36}, [this, d]
            {
                processor.setRoute(selection, static_cast<Destination>(d), !processor.readPattern(selection).routes[d]);
                refresh();
            });
            routes[d].setColour(juce::TextButton::textColourOnId, routeColors[d]);
        }
        initButton(velocity, "VOL", {542, 764, 60, 36}, [this]
        {
            processor.setVelocity(selection, !processor.readPattern(selection).velocity);
            refresh();
        });
        initButton(copy, "Copy", {672, 648, 52, 36}, [this] { clipboard = processor.readPattern(selection); refresh(); });
        initButton(paste, "Paste", {730, 648, 52, 36}, [this]
        {
            if (clipboard) processor.writePattern(selection, *clipboard);
            refresh();
        });
        initButton(patternMenuButton, "Steps", {268, 824, 74, 146}, [this] { patternMenu(); });

        control(attack, "Attack", {434, 510, 92, 106});
        control(sustain, "Sustain", {526, 510, 92, 106});
        control(decay, "Decay", {618, 510, 92, 106});
        control(swing, "Shuffle", {688, 710, 92, 106});

        for (int axis = 0; axis < 2; ++axis)
        {
            auto& list = axisSelectors[axis];
            for (std::size_t i = 0; i < paramCount; ++i)
                if (specs[i].choices.empty())
                    list.addItem(specs[i].name, static_cast<int>(i) + 1);
            list.onChange = [this, axis, &list]
            {
                if (list.getSelectedId() > 0)
                {
                    const auto target = static_cast<Param>(list.getSelectedId() - 1);
                    if (target == processor.axis(1 - axis))
                        processor.setAxis(1 - axis, processor.axis(axis));
                    processor.setAxis(axis, target);
                    refresh();
                }
            };
            list.setName(axis == 0 ? "X axis target" : "Y axis target");
            addAndMakeVisible(list);
            list.getProperties().set("noArrow", true);
            list.setBounds(424, 400 + axis * 38, 166, 32);
            initButton(axisPrevious[axis], "<", {398, 400 + axis * 38, 24, 32}, [this, axis]
            {
                auto& target = axisSelectors[axis];
                target.setSelectedItemIndex((target.getSelectedItemIndex() + target.getNumItems() - 1) % target.getNumItems());
            });
            initButton(axisNext[axis], ">", {592, 400 + axis * 38, 24, 32}, [this, axis]
            {
                auto& target = axisSelectors[axis];
                target.setSelectedItemIndex((target.getSelectedItemIndex() + 1) % target.getNumItems());
            });
        }
        xy.context = [this](juce::Component& anchor, Param x, Param y)
        {
            juce::PopupMenu menu;
            addMidiItems(menu, x, "X: ", 1);
            addMidiItems(menu, y, "Y: ", 4);
            show(menu, anchor, [this, x, y](int result)
            {
                if (result > 0) midiAction((result - 1) % 3 + 1, result > 3 ? y : x);
            });
        };

        modules();
        refresh();
        startTimerHz(30);
    }

    ~Surface() override
    {
        juce::PopupMenu::dismissAllActiveMenus();
        setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(background);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff221946), 1130.f, 0.f, background, 730.f, 430.f, true));
        g.fillRect(getLocalBounds());
        g.setColour(line);
        g.drawHorizontalLine(104, 24, 1116);
        juce::Path logo;
        logo.startNewSubPath(102, 101);
        for (auto point : std::array<juce::Point<float>, 13> {{{760, 101}, {760, 260}, {994, 260},
            {994, 682}, {758, 682}, {758, 995}, {662, 995}, {662, 205}, {206, 205},
            {206, 1047}, {447, 1047}, {447, 1153}, {102, 1153}}})
            logo.lineTo(point);
        logo.closeSubPath();
        logo.startNewSubPath(261, 260);
        for (auto point : std::array<juce::Point<float>, 13> {{{606, 260}, {606, 1047}, {1049, 1047},
            {1049, 205}, {810, 205}, {810, 101}, {1152, 101}, {1152, 1153}, {499, 1153},
            {499, 683}, {367, 683}, {367, 995}, {261, 995}}})
            logo.lineTo(point);
        logo.closeSubPath();
        logo.addRectangle(371, 371, 128, 207);
        logo.addRectangle(758, 371, 127, 207);
        logo.setUsingNonZeroWinding(false);
        logo.applyTransform(logo.getTransformToScaleToFit(32, 20, 72, 72, true));
        g.setColour(text);
        g.fillPath(logo);
        caption(g, "flex", {116, 21, 152, 72}, 64.f, text, Justification::centredLeft);
        box(g, {382, 114, 376, 370});
        caption(g, "Step Sequencer", {352, 486, 430, 24}, 17.f, text, Justification::centred, true);
        for (std::size_t i = 0; i < cards.size(); ++i)
        {
            const auto r = card(static_cast<int>(i));
            box(g, r);
            const auto heading = i >= 6 ? r.withTrimmedTop(34).removeFromTop(26)
                                        : r.withTrimmedLeft(48).withTrimmedRight(38).removeFromTop(30);
            caption(g, cards[i], heading, 15.f, text,
                    juce::Justification::centred, true);
        }
        caption(g, "Shape", {260, 254, 58, 15}, 11.f, muted, Justification::centredRight, true);
        caption(g, "Shape", {260, 666, 58, 15}, 11.f, muted, Justification::centredRight, true);
        g.setColour(line);
        g.drawHorizontalLine(982, 24, 1116);
        const auto target = processor.learningTarget();
        const auto status = target >= 0 ? "Move a MIDI CC to map " + juce::String(specs[static_cast<std::size_t>(target)].name)
                                       : footer;
        caption(g, status, {24, 983, 1000, 17}, 11.f, target >= 0 ? cyan : muted);
        caption(g, "v" APFLEX_RELEASE_VERSION, {1055, 983, 61, 17}, 11.f, muted, juce::Justification::centredRight);
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey && processor.learningTarget() >= 0)
        {
            processor.cancelLearn();
            return true;
        }
        return false;
    }

private:
    static constexpr std::array<const char*, 8> cards {"Enhancer", "Auto Pan", "Multimode Filter", "Filter Mod",
                                                      "Flanger", "Stereo Delay", "Reverb", "Master"};
    static juce::Rectangle<int> card(int i)
    {
        const std::array<juce::Rectangle<int>, 8> bounds {{
            {32, 826, 228, 150}, {32, 164, 296, 218}, {32, 386, 296, 190}, {32, 580, 296, 230},
            {800, 164, 304, 278}, {800, 446, 304, 248}, {900, 700, 100, 276}, {1004, 700, 100, 276}
        }};
        return bounds[static_cast<std::size_t>(i)];
    }

    void modules()
    {
        const auto at = [this](Param p, const char* label, int x, int y, int w, int h)
        { control(p, label, {x, y, w, h}); };
        at(colorOn, "On", 48, 832, 44, 24);
        at(excite, "Xcita", 42, 862, 96, 110);
        at(saturation, "Softsat", 142, 862, 96, 110);
        at(gateOn, "Trance Gate", 800, 710, 88, 48);
        at(panOn, "On", 48, 176, 44, 24);
        at(panSync, "Sync", 264, 176, 54, 24);
        at(panShape, "", 48, 218, 270, 32);
        at(panSource, "", 44, 270, 60, 72);
        at(panDepth, "Depth", 114, 268, 92, 106);
        at(panRate, "Rate", 214, 268, 92, 106);
        at(filterOn, "On", 48, 392, 44, 24);
        at(filterType, "", 48, 430, 270, 32);
        at(cutoff, "Cutoff", 42, 466, 92, 106);
        at(resonance, "Resonance", 142, 466, 92, 106);
        at(filterMix, "Mix", 242, 466, 82, 106);
        initButton(modEnabled, "On", {48, 590, 44, 24}, [this]
        {
            const auto source = processor.get(modSource);
            const bool enabled = processor.get(filterModOn) > 0.f && source > 0.f;
            processor.set(filterModOn, enabled ? 0.f : 1.f);
            if (!enabled && source == 0.f) processor.set(modSource, 1.f);
            refresh();
        });
        modEnabled.context = [this] { midiMenu(modEnabled, filterModOn); };
        at(modSync, "Sync", 264, 590, 54, 24);
        at(modShape, "", 48, 630, 270, 32);
        at(modSource, "", 44, 682, 60, 72);
        at(modDepth, "Depth", 114, 680, 92, 106);
        at(modRate, "Rate", 214, 680, 92, 106);
        at(flangeOn, "On", 820, 176, 44, 24);
        at(flangeDelay, "Delay", 814, 216, 92, 106);
        at(flangeRate, "Rate", 914, 216, 92, 106);
        at(flangeDepth, "Depth", 814, 326, 92, 106);
        at(flangeFeedback, "Feedback", 914, 326, 92, 106);
        at(flangeMix, "Mix", 1010, 272, 92, 106);
        at(delayOn, "On", 812, 452, 44, 24);
        at(delayFeedback, "Feedback", 812, 476, 92, 106);
        at(delayCutoff, "Cutoff", 812, 580, 92, 106);
        at(delayLeft, "L Rate", 934, 492, 56, 82);
        at(delayRight, "R Rate", 934, 590, 56, 82);
        at(delayMix, "Mix", 1010, 526, 92, 106);
        at(delaySync, "Sync", 1016, 650, 70, 28);
        at(reverbOn, "On", 924, 710, 52, 24);
        at(reverbSize, "Size", 902, 760, 96, 106);
        at(reverbMix, "Mix", 902, 866, 96, 106);
        initButton(masterEnabled, "On", {1028, 710, 52, 24}, [this]
        {
            processor.set(bypass, processor.get(bypass) == 0.f ? 1.f : 0.f);
            refresh();
        });
        masterEnabled.context = [this] { midiMenu(masterEnabled, bypass); };
        at(output, "Vol", 1006, 760, 96, 106);
        at(masterMix, "Mix", 1006, 866, 96, 106);
    }

    void control(Param id, const char* label, juce::Rectangle<int> bounds)
    {
        auto view = std::make_unique<ControlView>(processor, id, label,
            [this](juce::Component& target, Param p) { midiMenu(target, p); });
        view->setBounds(bounds);
        addAndMakeVisible(*view);
        if (id == gateOn)
            view->button.onClick = [this]
            {
                if (!processor.get(gateOn)) return;
                for (int i = 0; i < patternCount; ++i)
                    if (processor.readPattern(i).routes[gate]) return;
                processor.setRoute(selection, gate, true);
            };
        controls[id] = std::move(view);
    }

    void initButton(juce::TextButton& button, juce::String label, juce::Rectangle<int> bounds, std::function<void()> callback)
    {
        button.setButtonText(label);
        button.setBounds(bounds);
        button.onClick = std::move(callback);
        addAndMakeVisible(button);
    }

    using Handler = std::function<void(int)>;
    void show(juce::PopupMenu& menu, juce::Component& anchor, Handler handler)
    {
        menu.setLookAndFeel(&theme);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor),
            [safe = juce::Component::SafePointer<Surface>(this), handler = std::move(handler)](int result)
            {
                if (safe && result > 0) handler(result);
            });
    }

    void addMidiItems(juce::PopupMenu& menu, Param p, juce::String prefix, int first)
    {
        const auto cc = processor.midiController(p);
        menu.addItem(first, prefix + "MIDI Learn");
        menu.addItem(first + 1, prefix + "Remove MIDI mapping"
                                + (cc >= 0 ? " (CC " + juce::String(cc) + ")" : ""), cc >= 0);
        menu.addItem(first + 2, prefix + "Cancel Learn", processor.learningTarget() >= 0);
    }

    void midiAction(int result, Param p)
    {
        if (result == 1) processor.learn(p);
        if (result == 2) processor.clearMidi(p);
        if (result == 3) processor.cancelLearn();
    }

    void midiMenu(juce::Component& target, Param p)
    {
        juce::PopupMenu menu;
        const auto& param = processor.parameter(p);
        menu.addSectionHeader(juce::String(specs[p].name) + " / " + param.getCurrentValueAsText());
        addMidiItems(menu, p, {}, 1);
        if (specs[p].choices.empty())
        {
            menu.addSeparator();
            menu.addItem(4, "Linear knob drag", true, !processor.circularKnobs());
            menu.addItem(5, "Circular knob drag", true, processor.circularKnobs());
        }
        show(menu, target, [this, p](int result)
        {
            if (result < 4) midiAction(result, p);
            else processor.setCircularKnobs(result == 5);
            refresh();
        });
    }

    static juce::File libraryFolder(const juce::String& section)
    {
        return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
            .getChildFile("APflex").getChildFile("Library").getChildFile(section);
    }

    void loadLibraryProgram(const juce::File& file)
    {
        if (processor.loadPreset(file))
        {
            libraryProgram = file;
            libraryProgramName = processor.presetName();
        }
        else
            footer = "Could not load " + file.getFileName();
        refresh();
    }

    void stepPreset(int direction)
    {
        const auto index = processor.currentSlot();
        if (index < 0 && libraryProgram.existsAsFile() && processor.presetName() == libraryProgramName)
        {
            auto programs = libraryProgram.getParentDirectory().findChildFiles(juce::File::findFiles, false, "*.apflexpreset");
            programs.sort();
            const auto current = programs.indexOf(libraryProgram);
            if (current >= 0)
            {
                loadLibraryProgram(programs[(current + direction + programs.size()) % programs.size()]);
                return;
            }
        }
        processor.selectFactory(index < 0 ? (direction < 0 ? factoryCount - 1 : 0)
                                         : (index + direction + factoryCount) % factoryCount);
        refresh();
    }

    static constexpr int firstLibraryItem = 10 + factoryCount;

    void presetMenu()
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Initialize");
        menu.addItem(2, "Files...");
        for (int family = 0; family < static_cast<int>(categories.size()); ++family)
        {
            juce::PopupMenu group;
            for (int v = 0; v < static_cast<int>(variations.size()); ++v)
            {
                const auto slot = family * 16 + v;
                group.addItem(10 + slot, processor.slotName(slot), true, processor.currentSlot() == slot);
            }
            menu.addSubMenu(categories[family], group);
        }
        juce::Array<juce::File> files;
        juce::PopupMenu library;
        auto banks = libraryFolder("Presets").findChildFiles(juce::File::findDirectories, false);
        banks.sort();
        for (const auto& bank : banks)
        {
            auto programs = bank.findChildFiles(juce::File::findFiles, false, "*.apflexpreset");
            programs.sort();
            juce::PopupMenu group;
            for (const auto& file : programs)
            {
                group.addItem(firstLibraryItem + files.size(), file.getFileNameWithoutExtension());
                files.add(file);
            }
            if (!programs.isEmpty()) library.addSubMenu(bank.getFileName(), group);
        }
        if (!files.isEmpty()) menu.addSubMenu("Library", library);
        show(menu, preset, [this, files = std::move(files)](int result)
        {
            if (result >= firstLibraryItem)
            {
                loadLibraryProgram(files[result - firstLibraryItem]);
                return;
            }
            libraryProgram = juce::File();
            if (result == 1) processor.clearPreset();
            else if (result == 2) { fileMenu(); return; }
            else processor.selectFactory(result - 10);
            refresh();
        });
    }

    void chooseFile(bool save, const juce::String& title, const juce::String& extension,
                    std::function<bool(const juce::File&)> operation)
    {
        auto start = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        if (!save && extension.startsWith(".apflexpattern") && libraryFolder("Patterns").isDirectory())
            start = libraryFolder("Patterns");
        chooser = std::make_unique<juce::FileChooser>(title, start, "*" + extension);
        const int flags = juce::FileBrowserComponent::canSelectFiles | (save
            ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
            : juce::FileBrowserComponent::openMode);
        chooser->launchAsync(flags, [safe = juce::Component::SafePointer<Surface>(this), save, extension,
                                     operation = std::move(operation)](const juce::FileChooser& dialog)
        {
            if (!safe || dialog.getResult() == juce::File())
                return;
            auto file = dialog.getResult();
            if (save && !file.hasFileExtension(extension)) file = file.withFileExtension(extension);
            safe->footer = operation(file) ? (save ? "Saved " : "Loaded ") + file.getFileName()
                                          : "Could not " + juce::String(save ? "save " : "load ") + file.getFileName();
            safe->refresh();
        });
    }

    void fileMenu()
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Load preset...");
        menu.addItem(2, "Save preset...");
        menu.addSeparator();
        menu.addItem(3, "Store current in selected slot", processor.currentSlot() >= 0);
        menu.addItem(4, "Load bank...");
        menu.addItem(5, "Save bank A...");
        menu.addItem(6, "Save bank B...");
        menu.addSeparator();
        menu.addItem(7, "Import CamelSpace bank into A...");
        menu.addItem(8, "Import CamelSpace bank into B...");
        show(menu, preset, [this](int r)
        {
            if (r == 1) chooseFile(false, "Load APflex or CamelSpace preset", ".apflexpreset;*.fxp",
                                   [this](const auto& f) { return processor.loadPreset(f); });
            if (r == 2) chooseFile(true, "Save APflex preset", ".apflexpreset", [this](const auto& f) { return processor.savePreset(f); });
            if (r == 3) { processor.storeSlot(processor.currentSlot()); footer = "Stored in the current bank"; }
            if (r == 4) chooseFile(false, "Load APflex bank", ".apflexbank", [this](const auto& f) { return processor.loadBank(f); });
            if (r == 5 || r == 6)
                chooseFile(true, "Save APflex bank", ".apflexbank", [this, r](const auto& f) { return processor.saveBank(f, r - 5); });
            if (r == 7 || r == 8)
                chooseFile(false, "Import CamelSpace bank", ".fxb", [this, r](const auto& f) { return processor.importBank(f, r - 7); });
            refresh();
        });
    }

    void settingsMenu()
    {
        juce::PopupMenu menu, sizes;
        for (int scale : {70, 75, 85, 100, 125, 150})
            sizes.addItem(scale, juce::String(scale) + "%", true,
                          std::abs(processor.editorWidth() - width * scale / 100) <= 1);
        menu.addSubMenu("Interface size", sizes);
        menu.addSeparator();
        menu.addItem(1, "Linear knob drag", true, !processor.circularKnobs());
        menu.addItem(2, "Circular knob drag", true, processor.circularKnobs());
        show(menu, settings, [this](int result)
        {
            if (result == 1 || result == 2) processor.setCircularKnobs(result == 2);
            else if (auto* editor = findParentComponentOfClass<Editor>())
                editor->setSize(width * result / 100, height * result / 100);
        });
    }

    void aboutDialog()
    {
        aboutWindow = std::make_unique<juce::AlertWindow>("About APflex", "APflex v" APFLEX_RELEASE_VERSION "\nCreated by wavelogik\n\n"
            "A rhythmic multi-effect for VST3 and CLAP. Shape audio with eight step patterns, "
            "Auto Pan, Multimode Filter, Filter Mod, Enhancer, Flanger, Stereo Delay, and stereo Reverb.\n\n"
            "Independently written open-source DSP with reference-calibrated controls and room responses. "
            "Some extended filter modes and interpolated room settings remain approximations.\n\n"
            "Windows, Linux, and macOS\nAGPL-3.0-only\nhttps://github.com/logik93/APflex",
            juce::MessageBoxIconType::NoIcon, this);
        aboutWindow->setLookAndFeel(&theme);
        aboutWindow->addButton("Close", 1, juce::KeyPress(juce::KeyPress::returnKey), juce::KeyPress(juce::KeyPress::escapeKey));
        aboutWindow->enterModalState(true, juce::ModalCallbackFunction::create(
            [safe = juce::Component::SafePointer<Surface>(this)](int)
            { if (safe) safe->aboutWindow.reset(); }), false);
    }

    void patternMenu()
    {
        juce::PopupMenu menu;
        menu.addItem(9, "Load Preset");
        menu.addItem(10, "Save Preset");
        menu.addSeparator();
        menu.addItem(1, "Clear");
        menu.addItem(2, "Vol All");
        menu.addItem(3, "Vol Every 2");
        menu.addItem(4, "Vol Every 4");
        menu.addItem(5, "Tie All");
        menu.addItem(11, "Randomize");
        menu.addSeparator();
        menu.addItem(7, "Move Left");
        menu.addItem(8, "Move Right");
        menu.addSeparator();
        menu.addItem(12, "Midi Trigger On", true, processor.get(midiTrigger) != 0.f);
        menu.addItem(13, "Midi Trigger Off", true, processor.get(midiTrigger) == 0.f);
        show(menu, patternMenuButton, [this](int result)
        {
            const auto index = selection;
            if (result == 9 || result == 10)
            {
                chooseFile(result == 10, result == 10 ? "Save step preset" : "Load step preset",
                           result == 10 ? ".apflexpattern" : ".apflexpattern;*.csp",
                           [this, result, index](const auto& file)
                           { return result == 10 ? processor.savePattern(file, index) : processor.loadPattern(file, index); });
                return;
            }
            if (result == 12 || result == 13)
            {
                processor.set(midiTrigger, result == 12 ? 1.f : 0.f);
                refresh();
                return;
            }
            auto pattern = processor.readPattern(index);
            if (result <= 4)
            {
                const int stride = result == 2 ? 1 : result == 3 ? 2 : 4;
                for (int step = 0; step < stepCount; ++step)
                    pattern.levels[step] = result != 1 && step % stride == 0 ? 1.f : 0.f;
            }
            if (result == 5) pattern.ties.fill(true);
            if (result == 11)
            {
                auto& random = juce::Random::getSystemRandom();
                for (auto& level : pattern.levels)
                    level = pattern.velocity ? random.nextFloat() : (random.nextBool() ? 1.f : 0.f);
            }
            if (result == 7 || result == 8)
            {
                const auto offset = result == 7 ? 1 : stepCount - 1;
                std::rotate(pattern.levels.begin(), pattern.levels.begin() + offset, pattern.levels.end());
                std::rotate(pattern.ties.begin(), pattern.ties.begin() + offset, pattern.ties.end());
            }
            processor.writePattern(index, pattern);
            refresh();
        });
    }

    void refresh()
    {
        const auto p = processor.readPattern(selection);
        for (int i = 0; i < patternCount; ++i)
            patterns[i].setToggleState(i == selection, juce::dontSendNotification);
        for (int d = 0; d < destinationCount; ++d)
            routes[d].setToggleState(p.routes[d], juce::dontSendNotification);
        velocity.setToggleState(p.velocity, juce::dontSendNotification);
        paste.setEnabled(clipboard.has_value());
        auto readout = processor.presetName();
        for (std::size_t i = 0; i < controls.size(); ++i)
            if (controls[i] && controls[i]->isMouseOverOrDragging(true))
                readout = juce::String(specs[i].name) + "  " + processor.parameter(static_cast<Param>(i)).getCurrentValueAsText();
        for (auto* dial : {&panClock, &modClock, &leftClock, &rightClock, &patternClock})
            if (dial->isVisible() && dial->isMouseOverOrDragging(true))
                readout = dial->readout();
        preset.setButtonText(readout);
        for (int axis = 0; axis < 2; ++axis)
            axisSelectors[axis].setSelectedId(static_cast<int>(processor.axis(axis)) + 1, juce::dontSendNotification);

        const auto circular = processor.circularKnobs();
        if (circular != useCircularKnobs)
        {
            for (auto& view : controls)
                if (view) view->setCircular(circular);
            for (auto* dial : {&panClock, &modClock, &leftClock, &rightClock, &patternClock})
                dial->setCircular(circular);
            useCircularKnobs = circular;
        }
        const auto clock = [this](Param sync, Param rate, RhythmDial& dial)
        {
            const bool locked = processor.get(sync) != 0.f;
            controls[rate]->setVisible(!locked);
            dial.setVisible(locked);
            dial.refresh();
        };
        clock(panSync, panRate, panClock);
        clock(modSync, modRate, modClock);
        clock(delaySync, delayLeft, leftClock);
        clock(delaySync, delayRight, rightClock);
        patternClock.refresh();
        controls[panSource]->refreshSource();
        controls[modSource]->refreshSource();
        const auto source = processor.get(modSource);
        modEnabled.setToggleState(source > 0.f && processor.get(filterModOn) > 0.f, dontSendNotification);
        masterEnabled.setToggleState(processor.get(bypass) == 0.f, dontSendNotification);
        grid.repaint();
        xy.repaint();
        meter.repaint();
        repaint(24, 983, 1000, 17);
    }

    void timerCallback() override { refresh(); }

    Processor& processor;
    Theme theme;
    juce::TooltipWindow tips;
    int selection = 0;
    StepGrid grid;
    XYPad xy;
    RhythmDial panClock, modClock, leftClock, rightClock, patternClock;
    ContextWidget<TextButton> modEnabled, masterEnabled;
    Meter meter;
    std::array<juce::TextButton, patternCount> patterns;
    std::array<juce::TextButton, destinationCount> routes;
    std::array<juce::ComboBox, 2> axisSelectors;
    std::array<juce::TextButton, 2> axisPrevious, axisNext;
    juce::TextButton previous, next, preset, shuffle, velocity, copy, paste, patternMenuButton, settings, about;

    std::array<std::unique_ptr<ControlView>, paramCount> controls;
    std::optional<Pattern> clipboard;
    juce::File libraryProgram;
    juce::String libraryProgramName;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::AlertWindow> aboutWindow;
    juce::String footer;
    bool useCircularKnobs = false;
};

Editor::Editor(Processor& p) : juce::AudioProcessorEditor(p), processor(p), surface(std::make_unique<Surface>(p))
{
    addAndMakeVisible(*surface);
    setResizable(true, true);
    setResizeLimits(798, 700, 1710, 1500);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(width) / height);
    setSize(processor.editorWidth(), juce::roundToInt(processor.editorWidth() * static_cast<double>(height) / width));
    ready = true;
    startTimerHz(15);
}

Editor::~Editor() = default;

void Editor::timerCallback()
{
    const auto remembered = processor.editorWidth();
    if (remembered != getWidth() && !juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        setSize(remembered, juce::roundToInt(remembered * static_cast<double>(height) / width));
}

void Editor::resized()
{
    const auto scale = std::min(getWidth() / static_cast<float>(width), getHeight() / static_cast<float>(height));
    surface->setTransform(juce::AffineTransform::scale(scale));
    if (ready) processor.setEditorWidth(getWidth());
}
}
