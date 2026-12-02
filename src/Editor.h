// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "Processor.h"

namespace apflex
{
class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void resized() override;

private:
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void fileDragEnter(const juce::StringArray&, int, int) override;
    void fileDragExit(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;
    void saveSizePreference();
    int pendingWidth = 0;
    juce::uint32 lastResize = 0;
    void timerCallback() override;
    Processor& processor;
    bool ready = false;
    class Surface;
    std::unique_ptr<Surface> surface;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};
}
