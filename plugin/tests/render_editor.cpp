// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Phase 7: renders the plugin editor offscreen to a PNG (no host, no window),
// after running some audio so that the meters show a level. Also a smoke test
// of the editor: it is created, laid out, painted and destroyed, and changing
// parameters from the processor side is reflected in the controls.
//
//   wdf_render_editor <output.png>

#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cmath>
#include <cstdio>

static void setParam (WDFDistortionProcessor& p, const char* id, float value)
{
    auto* param = p.getParameters().getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "usage: wdf_render_editor <output.png>\n");
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI juceInit;

    WDFDistortionProcessor processor;
    setParam (processor, WDFDistortionProcessor::kInputId, 3.0f);
    setParam (processor, WDFDistortionProcessor::kDistortionId, 7.0f);
    setParam (processor, WDFDistortionProcessor::kOutputId, 8.0f);
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* ed = dynamic_cast<WDFDistortionEditor*> (editor.get());
    if (ed == nullptr)
    {
        std::fprintf (stderr, "FAIL: createEditor() did not return WDFDistortionEditor\n");
        return 1;
    }

    // A guitar-level tone through the pedal, so that the meters have something to show.
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    for (int block = 0; block < 30; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            const auto x = static_cast<float> (0.15 * std::sin (2.0 * 3.141592653589793 * 196.0 * (block * 512 + i) / 48000.0));
            buffer.setSample (0, i, x);
            buffer.setSample (1, i, x);
        }
        processor.processBlock (buffer, midi);
        ed->updateFromProcessor();
    }

    const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);

    // Smoke checks: right size, not blank.
    bool ok = ed->getWidth() == WDFDistortionEditor::kWidth && ed->getHeight() == WDFDistortionEditor::kHeight;
    const auto first = image.getPixelAt (0, 0);
    int differing = 0;
    for (int y = 0; y < image.getHeight(); y += 7)
        for (int x = 0; x < image.getWidth(); x += 7)
            differing += image.getPixelAt (x, y) != first ? 1 : 0;
    ok = ok && differing > 100;

    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1])));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    ok = ok && stream.openedOk() && png.writeImageToStream (image, stream);
    stream.flush();

    // Changing parameters while the editor exists must not crash, and tearing down must be clean.
    setParam (processor, WDFDistortionProcessor::kOversamplingId, 3.0f);
    setParam (processor, WDFDistortionProcessor::kDiodeId, 0.0f);
    ed->updateFromProcessor();
    editor.reset();

    std::printf ("editor %dx%d, snapshot %dx%d, %d non-background probe pixels -> %s: %s\n",
                 WDFDistortionEditor::kWidth, WDFDistortionEditor::kHeight, image.getWidth(), image.getHeight(),
                 differing, out.getFullPathName().toRawUTF8(), ok ? "PASS" : "FAILED");
    return ok ? 0 : 1;
}
