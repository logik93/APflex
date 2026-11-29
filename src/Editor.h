// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Processor.h"

namespace apflex
{
class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void resized() override;

private:
    void timerCallback() override;
    Processor& processor;
    bool ready = false;
    class Surface;
    std::unique_ptr<Surface> surface;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};
}
