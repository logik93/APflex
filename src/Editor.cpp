// SPDX-License-Identifier: AGPL-3.0-only
#include "Editor.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace apflex
{
namespace
{
using namespace juce;
constexpr int width = 1160, height = 746;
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
    }

    Font getTextButtonFont(TextButton&, int buttonHeight) override { return font(buttonHeight < 26 ? 12.f : 13.f, true); }
    Font getComboBoxFont(ComboBox&) override { return font(12.f); }
    Font getPopupMenuFont() override { return font(14.f); }

    void positionComboBoxText(ComboBox& box, Label& label) override
    {
        label.setBounds(1, 1, box.getWidth() - 23, box.getHeight() - 2);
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
        if (spec.choices == "Off|On")
        {
            button.setButtonText(title);
            button.setClickingTogglesState(true);
            buttonAttachment = std::make_unique<Attachment::ButtonAttachment>(state, parameterId, button);
            bind(button, menu);
        }
        else if (!spec.choices.empty())
        {
            combo.addItemList(StringArray::fromTokens(String(spec.choices.data()), "|", ""), 1);
            combo.setJustificationType(Justification::centredLeft);
            comboAttachment = std::make_unique<Attachment::ComboBoxAttachment>(state, parameterId, combo);
            bind(combo, menu);
            if (id == filterType || id == panShape || id == modShape)
            {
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
            slider.setTextBoxStyle(Slider::TextBoxBelow, false, 61, 17);
            slider.setColour(Slider::textBoxOutlineColourId, line);
            slider.setColour(Slider::textBoxBackgroundColourId, panel);
            slider.setRotaryParameters(3.8f, 8.77f, true);
            slider.setDoubleClickReturnValue(true, spec.initial);
            slider.setPopupMenuEnabled(false);
            slider.setVelocityModeParameters(.8, 1, 0.0, true, ModifierKeys::shiftModifier);
            sliderAttachment = std::make_unique<Attachment::SliderAttachment>(state, parameterId, slider);
            bind(slider, menu);
        }
        setName(spec.name);
    }

    void paint(Graphics& g) override
    {
        if (!buttonAttachment && title.isNotEmpty())
            caption(g, title, getLocalBounds().removeFromTop(15), 11.f, muted,
                    sliderAttachment ? Justification::centred : Justification::centredLeft, true);
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        if (buttonAttachment) button.setBounds(bounds);
        if (comboAttachment)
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
        if (sliderAttachment) slider.setBounds(bounds.withTrimmedTop(15));
    }

    void setCircular(bool enabled)
    {
        if (sliderAttachment)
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
    ContextWidget<Slider> slider;
    std::unique_ptr<Attachment::ButtonAttachment> buttonAttachment;
    std::unique_ptr<Attachment::ComboBoxAttachment> comboAttachment;
    std::unique_ptr<Attachment::SliderAttachment> sliderAttachment;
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
            if (level > 0.f)
            {
                auto bar = column.reduced(4.f, 0.f);
                bar.removeFromTop((1.f - level) * bar.getHeight());
                g.setGradientFill(ColourGradient(violet.brighter(.14f), bar.getTopLeft(),
                                                  Colour(0xff5246a0), bar.getBottomRight(), false));
                g.fillRoundedRectangle(bar, 3.f);
                g.setColour(cyan.withAlpha(.65f));
                g.fillRect(bar.getX() + 2.f, bar.getY() + 1.f, bar.getWidth() - 4.f, 1.f);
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
        static constexpr int top = 12, bottom = 155;
        const auto toY = [](float db) { return bottom - (bottom - top) * jlimit(0.f, 1.f, (db + 60.f) / 63.f); };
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
            caption(g, ch == 0 ? "L" : "R", {roundToInt(x), 158, 18, 16}, 11.f, muted, Justification::centred);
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
        : processor(p), tips(this, 520), grid(p, selection), xy(p), meter(p)
    {
        setLookAndFeel(&theme);
        setSize(width, height);
        addAndMakeVisible(grid);
        addAndMakeVisible(xy);
        addAndMakeVisible(meter);
        grid.setBounds(320, 555, 520, 146);
        xy.setBounds(320, 137, 395, 176);
        meter.setBounds(726, 137, 114, 176);

        initButton(previous, "<", {304, 26, 29, 35}, [this] { stepPreset(-1); });
        initButton(next, ">", {627, 26, 29, 35}, [this] { stepPreset(1); });
        initButton(preset, processor.presetName(), {339, 26, 282, 35}, [this] { presetMenu(); });
        initButton(shuffle, "Randomize", {671, 26, 107, 35}, [this] { processor.randomize(selection); });
        initButton(files, "Files", {785, 26, 71, 35}, [this] { fileMenu(); });

        for (int i = 0; i < patternCount; ++i)
        {
            initButton(patterns[i], juce::String(i + 1), {320 + i * 29, 477, 26, 29},
                       [this, i] { selection = i; refresh(); });
            patterns[i].setTooltip("Edit pattern " + juce::String(i + 1));
        }
        for (int d = 0; d < destinationCount; ++d)
        {
            const auto name = std::array<const char*, destinationCount> {"Gate", "Pan", "Filter"}[d];
            initButton(routes[d], name, {565 + d * 60, 477, 54, 29}, [this, d]
            {
                processor.setRoute(selection, static_cast<Destination>(d), !processor.readPattern(selection).routes[d]);
                refresh();
            });
            routes[d].setColour(juce::TextButton::textColourOnId, routeColors[d]);
        }
        initButton(velocity, "Variable", {758, 477, 82, 29}, [this]
        {
            processor.setVelocity(selection, !processor.readPattern(selection).velocity);
            refresh();
        });
        initButton(copy, "Copy", {320, 515, 54, 28}, [this] { clipboard = processor.readPattern(selection); refresh(); });
        initButton(paste, "Paste", {380, 515, 54, 28}, [this]
        {
            if (clipboard) processor.writePattern(selection, *clipboard);
            refresh();
        });
        initButton(patternMenuButton, "Steps", {440, 515, 68, 28}, [this] { patternMenu(); });

        control(length, "Bars", {320, 422, 68, 41});
        control(lengthFeel, "Timing", {395, 422, 89, 41});
        control(attack, "Attack", {491, 394, 59, 69});
        control(sustain, "Sustain", {554, 394, 61, 69});
        control(decay, "Decay", {619, 394, 59, 69});
        control(swing, "Swing", {683, 394, 59, 69});
        control(midiTrigger, "MIDI Trigger", {749, 434, 91, 29});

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
            list.setBounds(338 + axis * 207, 325, 169, 28);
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

    ~Surface() override { setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(background);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff221946), 1130.f, 0.f, background, 730.f, 430.f, true));
        g.fillRect(getLocalBounds());
        g.setColour(line);
        g.drawHorizontalLine(74, 24, 1136);


        g.setGradientFill(juce::ColourGradient(cyan, 24.f, 22.f, violet, 61.f, 59.f, false));
        g.fillRoundedRectangle(24, 22, 37, 37, 8);
        caption(g, "AP", {24, 22, 37, 37}, 21.f, background, juce::Justification::centred, true);
        caption(g, "APflex", {70, 19, 128, 28}, 25.f, text, juce::Justification::centredLeft, true);
        caption(g, "RHYTHMIC MULTI-FX", {71, 49, 123, 12}, 10.f, muted, juce::Justification::centredLeft, true);


        box(g, {304, 82, 552, 286});
        box(g, {304, 378, 552, 332});
        caption(g, "Performance XY", {320, 91, 285, 24}, 18.f, text, juce::Justification::centredLeft, true);
        caption(g, "Output peak", {726, 113, 114, 17}, 11.f, muted, juce::Justification::centred, true);
        caption(g, "Step sequencer", {320, 386, 166, 24}, 18.f, text, juce::Justification::centredLeft, true);
        caption(g, "X", {320, 325, 16, 28}, 12.f, cyan, juce::Justification::centredLeft, true);
        caption(g, "Y", {527, 325, 16, 28}, 12.f, violet, juce::Justification::centredLeft, true);

        for (std::size_t i = 0; i < cards.size(); ++i)
        {
            const auto r = card(static_cast<int>(i));
            box(g, r);
            caption(g, cards[i], r.withTrimmedLeft(13).removeFromTop(36), 15.f, text,
                    juce::Justification::centredLeft, true);
            g.setColour(line);
            g.drawHorizontalLine(r.getY() + 36, static_cast<float>(r.getX() + 12), static_cast<float>(r.getRight() - 12));
        }
        g.setColour(line);
        g.drawHorizontalLine(720, 24, 1136);
        const auto target = processor.learningTarget();
        const auto status = target >= 0 ? "Move a MIDI CC to map " + juce::String(specs[static_cast<std::size_t>(target)].name)
                                       : footer;
        caption(g, status, {24, 724, 1000, 17}, 11.f, target >= 0 ? cyan : muted);
        caption(g, "v" APFLEX_RELEASE_VERSION, {1075, 724, 61, 17}, 11.f, muted, juce::Justification::centredRight);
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
        constexpr std::array<int, 4> rows {3, 0, 1, 2};
        if (i < 4)
            return {24, 82 + rows[static_cast<std::size_t>(i)] * 158, 272, 154};
        if (i == 4)
            return {864, 82, 272, 196};
        if (i == 5)
            return {864, 288, 272, 222};
        return {i == 6 ? 864 : 1004, 520, 132, 190};
    }

    void modules()
    {
        const auto b = [this](int module, Param p, const char* label)
        {
            auto r = card(module);
            control(p, label, {r.getRight() - 56, r.getY() + 8, 44, 22});
        };
        const auto c = [this](int module, Param p, const char* label, int x, int y, int w, int h)
        {
            auto r = card(module);
            control(p, label, {r.getX() + x, r.getY() + y, w, h});
        };

        b(0, colorOn, "On");
        control(gateOn, "Trance Gate", {731, 515, 109, 28});
        c(0, excite, "Exciter", 42, 51, 75, 89);
        c(0, saturation, "Saturation", 150, 51, 75, 89);

        b(1, panOn, "On");
        c(1, panSource, "Source", 13, 43, 63, 40);
        c(1, panShape, "Shape", 82, 43, 104, 40);
        c(1, panSync, "Clock", 192, 43, 66, 40);
        c(1, panDepth, "Depth", 13, 85, 66, 64);
        c(1, panRate, "Rate", 92, 85, 75, 64);
        c(1, panDivision, "Division", 92, 92, 76, 43);
        c(1, panFeel, "Timing", 175, 92, 83, 43);

        b(2, filterOn, "On");
        c(2, filterType, "Mode", 13, 42, 245, 40);
        c(2, cutoff, "Cutoff", 14, 85, 69, 64);
        c(2, resonance, "Resonance", 99, 85, 73, 64);
        c(2, filterMix, "Mix", 187, 85, 68, 64);

        c(3, modSource, "Source", 13, 43, 63, 40);
        c(3, modShape, "Shape", 82, 43, 104, 40);
        c(3, modSync, "Clock", 192, 43, 66, 40);
        c(3, modDepth, "Depth", 13, 85, 66, 64);
        c(3, modRate, "Rate", 92, 85, 75, 64);
        c(3, modDivision, "Division", 92, 92, 76, 43);
        c(3, modFeel, "Timing", 175, 92, 83, 43);

        b(4, flangeOn, "On");
        c(4, flangeDelay, "Delay", 13, 46, 70, 54);
        c(4, flangeRate, "Rate", 100, 46, 70, 54);
        c(4, flangeDepth, "Depth", 13, 120, 70, 65);
        c(4, flangeFeedback, "Feedback", 100, 120, 70, 65);
        c(4, flangeMix, "Mix", 187, 84, 70, 70);

        b(5, delayOn, "On");
        c(5, delaySync, "Clock", 13, 43, 56, 40);
        c(5, delayLeft, "Left", 86, 41, 55, 51);
        c(5, delayRight, "Right", 158, 41, 55, 51);
        c(5, delayLeftDivision, "Left", 74, 43, 51, 40);
        c(5, delayRightDivision, "Right", 130, 43, 51, 40);
        const auto delayCard = card(5);
        initButton(delayTiming, "Timing", {delayCard.getX() + 186, delayCard.getY() + 58, 73, 25},
                   [this] { delayTimingMenu(); });
        delayTiming.setTooltip("Set the left and right echo timing independently");
        c(5, delayFeedback, "Feedback", 13, 105, 76, 79);
        c(5, delayCutoff, "Damping", 97, 105, 76, 79);
        c(5, delayMix, "Mix", 181, 105, 76, 79);

        b(6, reverbOn, "On");
        c(6, reverbSize, "Size", 30, 41, 72, 69);
        c(6, reverbMix, "Mix", 30, 114, 72, 69);

        b(7, bypass, "Bypass");
        c(7, masterMix, "Global Mix", 30, 114, 72, 69);
        c(7, output, "Output", 30, 41, 72, 69);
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
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor),
            [safe = juce::Component::SafePointer<Surface>(this), handler = std::move(handler)](int result)
            {
                if (safe && result > 0) handler(result);
            });
    }

    void delayTimingMenu()
    {
        juce::PopupMenu menu;
        const auto addTiming = [this, &menu](Param param, const char* label, int first)
        {
            menu.addSectionHeader(label);
            const auto choices = juce::StringArray::fromTokens(juce::String(specs[param].choices.data()), "|", "");
            for (int i = 0; i < choices.size(); ++i)
                menu.addItem(first + i, choices[i], true, processor.get(param) == static_cast<float>(i));
        };
        addTiming(delayFeel, "Left echo", 1);
        menu.addSeparator();
        addTiming(delayRightFeel, "Right echo", 4);
        show(menu, delayTiming, [this](int result)
        {
            if (result < 4)
                processor.set(delayFeel, static_cast<float>(result - 1));
            else
                processor.set(delayRightFeel, static_cast<float>(result - 4));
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

    void stepPreset(int direction)
    {
        const auto index = processor.currentSlot();
        processor.selectFactory(index < 0 ? (direction < 0 ? factoryCount - 1 : 0)
                                         : (index + direction + factoryCount) % factoryCount);
        refresh();
    }

    void presetMenu()
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Initialize");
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
        show(menu, preset, [this](int result)
        {
            if (result == 1) processor.clearPreset();
            else processor.selectFactory(result - 10);
            refresh();
        });
    }

    void chooseFile(bool save, const juce::String& title, const juce::String& extension,
                    std::function<bool(const juce::File&)> operation)
    {
        const auto start = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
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
        show(menu, files, [this](int r)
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

    void patternMenu()
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Clear levels");
        menu.addItem(2, "All steps");
        menu.addItem(3, "Every 2 steps");
        menu.addItem(4, "Every 4 steps");
        menu.addItem(5, "Tie all");
        menu.addItem(6, "Untie all");
        menu.addItem(7, "Rotate left");
        menu.addItem(8, "Rotate right");
        menu.addSeparator();
        menu.addItem(9, "Load pattern...");
        menu.addItem(10, "Save pattern...");
        show(menu, patternMenuButton, [this](int r)
        {
            const auto index = selection;
            if (r >= 9)
            {
                chooseFile(r == 10, r == 10 ? "Save APflex pattern" : "Load APflex or CamelSpace pattern",
                           r == 10 ? ".apflexpattern" : ".apflexpattern;*.csp",
                           [this, r, index](const auto& f)
                           { return r == 10 ? processor.savePattern(f, index) : processor.loadPattern(f, index); });
                return;
            }
            auto pattern = processor.readPattern(index);
            if (r <= 4)
            {
                const int stride = r == 2 ? 1 : r == 3 ? 2 : 4;
                for (int s = 0; s < stepCount; ++s)
                    pattern.levels[s] = r != 1 && s % stride == 0 ? 1.f : 0.f;
            }
            if (r == 5 || r == 6) pattern.ties.fill(r == 5);
            if (r == 7 || r == 8)
            {
                const auto offset = r == 7 ? 1 : stepCount - 1;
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
        preset.setButtonText(processor.presetName());
        for (int axis = 0; axis < 2; ++axis)
            axisSelectors[axis].setSelectedId(static_cast<int>(processor.axis(axis)) + 1, juce::dontSendNotification);

        const auto circular = processor.circularKnobs();
        if (circular != useCircularKnobs)
        {
            for (auto& view : controls)
                if (view) view->setCircular(circular);
            useCircularKnobs = circular;
        }
        auto clock = [this](Param sync, Param hz, Param division, Param feel)
        {
            const bool locked = processor.get(sync) != 0.f;
            controls[hz]->setVisible(!locked);
            controls[division]->setVisible(locked);
            controls[feel]->setVisible(locked);
        };
        clock(panSync, panRate, panDivision, panFeel);
        clock(modSync, modRate, modDivision, modFeel);
        const bool syncDelay = processor.get(delaySync) != 0.f;
        controls[delayLeft]->setVisible(!syncDelay);
        controls[delayRight]->setVisible(!syncDelay);
        controls[delayLeftDivision]->setVisible(syncDelay);
        controls[delayRightDivision]->setVisible(syncDelay);
        delayTiming.setVisible(syncDelay);
        grid.repaint();
        xy.repaint();
        meter.repaint();
        repaint(24, 724, 1000, 17);
    }

    void timerCallback() override { refresh(); }

    Processor& processor;
    Theme theme;
    juce::TooltipWindow tips;
    int selection = 0;
    StepGrid grid;
    XYPad xy;
    Meter meter;
    std::array<juce::TextButton, patternCount> patterns;
    std::array<juce::TextButton, destinationCount> routes;
    std::array<juce::ComboBox, 2> axisSelectors;
    juce::TextButton previous, next, preset, shuffle, files, velocity, copy, paste, patternMenuButton;
    juce::TextButton delayTiming;
    std::array<std::unique_ptr<ControlView>, paramCount> controls;
    std::optional<Pattern> clipboard;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String footer;
    bool useCircularKnobs = false;
};

Editor::Editor(Processor& p) : juce::AudioProcessorEditor(p), surface(std::make_unique<Surface>(p))
{
    addAndMakeVisible(*surface);
    setResizable(true, true);
    setResizeLimits(870, 559, 1740, 1119);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(width) / height);
    setSize(width, height);
}

Editor::~Editor() = default;

void Editor::resized()
{
    const auto scale = std::min(getWidth() / static_cast<float>(width), getHeight() / static_cast<float>(height));
    surface->setTransform(juce::AffineTransform::scale(scale));
}
}
