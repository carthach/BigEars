#pragma once

#include "PluginProcessor.h"
#include "BinaryData.h"
#include "melatonin_inspector/melatonin_inspector.h"
#include "LookAndFeelEq31.h"
#include <juce_gui_basics/juce_gui_basics.h>

class GraphicEqPluginEditor : public juce::AudioProcessorEditor,
                              public juce::ChangeListener,
                              public juce::Button::Listener,
                              private juce::Timer
{
public:
    GraphicEqPluginEditor(PluginProcessor&);
    ~GraphicEqPluginEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void buttonClicked(juce::Button* button) override;
    void timerCallback() override;

private:
    PluginProcessor& processorRef;
    
    juce::OwnedArray<juce::ToggleButton> sourceButtons;
    juce::TextButton startTestButton;
    juce::TextButton loadFileButton;
    juce::TextButton clearFileButton;
    juce::TextButton resetButton;
    juce::ToggleButton loopButton;
    juce::Label fileInfoLabel;
    juce::Slider progressSlider;
    
    juce::OwnedArray<juce::Slider> eqSliders;
    juce::OwnedArray<juce::Label> sliderLabels;
    juce::Rectangle<int> spectrumAreaRect; // used to draw outside dB ruler

    // Simple spectrum component embedded in the editor
    class SpectrumComponent : public juce::Component, private juce::Timer
    {
    public:
        SpectrumComponent(PluginProcessor& proc) : processor(proc), window(PluginProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann, false)
        {
            spectrumBuffer.resize(PluginProcessor::fftSize * 2);
            startTimerHz(25); // Slightly reduced for smoother performance
            // Precompute log10 of ISO band frequencies
            for (int i = 0; i < NUMBANDS; ++i)
                logBands[i] = std::log10(eqFrequencies[i]);
            
            // Pre-allocate vectors for better performance
            smoothedData.reserve(512);
            smoothedPeakData.reserve(512);
            smoothedX.reserve(512);
        }
        
        void mouseDown(const juce::MouseEvent& event) override
        {
            // Handle mouse clicks on spectrum for interactive control
            auto bounds = getLocalBounds().toFloat();
            auto sliderArea = bounds.reduced(8, 8).withBottom(bounds.getBottom() - 28);
            
            // Calculate which band was clicked
            float colWidth = sliderArea.getWidth() / (float)NUMBANDS;
            int bandIndex = (int)((event.position.x - sliderArea.getX()) / colWidth);
            
            if (bandIndex >= 0 && bandIndex < NUMBANDS)
            {
                // Calculate dB value from Y position
                float norm = (sliderArea.getBottom() - event.position.y) / sliderArea.getHeight();
                float dB = (norm * 30.0f) - 15.0f; // Convert to -15 to +15 range
                dB = juce::jlimit(-15.0f, 15.0f, dB);
                
                // Set the slider value
                processor.sliders[bandIndex].setValue(dB);
            }
        }
        
        void mouseDrag(const juce::MouseEvent& event) override
        {
            // Handle mouse drag for smooth control
            mouseDown(event);
        }

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat();
            
            // Hardware-style background like dbx iEQ-31
            g.setColour(juce::Colour(0xff1A1A1A));
            g.fillRoundedRectangle(bounds, 4.0f);
            
            // Subtle border
            g.setColour(juce::Colour(0xff333333));
            g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

            auto area = bounds.reduced(8, 8);
            const float colWidth = area.getWidth() / (float)NUMBANDS;
            
            // Draw discrete spectral analysis behind each slider
            for (int i = 0; i < NUMBANDS; ++i)
            {
                auto colArea = juce::Rectangle<float>(area.getX() + i * colWidth, area.getY(), colWidth, area.getHeight());
                
                // Draw very subtle meter background
                g.setColour(juce::Colour(0xff0F0F0F).withAlpha(0.3f));
                g.fillRect(colArea);
                
                // Draw discrete spectral analysis if we have data
                if (!bandLevels.empty() && i < bandLevels.size())
                {
                    float level = bandLevels[i];
                    // Clamp to -15 to +15 range and normalize
                    level = juce::jlimit(-15.0f, 15.0f, level);
                    float levelNorm = (level + 15.0f) / 30.0f; // 0 to 1 range
                    
                    // Very subtle, transparent meter
                    auto meterArea = colArea.withTop(colArea.getBottom() - levelNorm * colArea.getHeight());
                    
                    // Discrete, transparent gradient - very subtle like hardware
                    juce::ColourGradient meterGradient(
                        juce::Colour(0xff00FF00).withAlpha(0.08f), // Very transparent green
                        meterArea.getX(), meterArea.getBottom(),
                        juce::Colour(0xffFFD700).withAlpha(0.12f), // Very transparent gold
                        meterArea.getX(), meterArea.getY(),
                        false
                    );
                    meterGradient.addColour(0.7f, juce::Colour(0xffFF4500).withAlpha(0.10f)); // Very transparent orange
                    meterGradient.addColour(0.9f, juce::Colour(0xffFF0000).withAlpha(0.15f)); // Very transparent red
                    
                    g.setGradientFill(meterGradient);
                    g.fillRect(meterArea);
                    
                    // Very subtle highlight
                    g.setColour(juce::Colour(0xffFFFFFF).withAlpha(0.05f));
                    g.fillRect(meterArea.withHeight(1.0f));
                }
            }
            
            // Draw horizontal dB reference lines ON TOP of everything
            g.setColour(juce::Colour(0xff666666).withAlpha(0.8f));
            g.setFont(10.0f);
            const float dBMarks[] = { 15.0f, 12.0f, 6.0f, 0.0f, -6.0f, -12.0f, -15.0f };
            
            // Account for the 20-pixel margin at bottom where frequency labels are
            auto sliderArea = area.withBottom(area.getBottom() - 20);
            
            for (float dB : dBMarks)
            {
                float norm = (dB + 15.0f) / 30.0f; // Convert to 0-1 range (-15 to +15)
                float y = sliderArea.getBottom() - norm * sliderArea.getHeight();
                
                // Draw horizontal line across all columns
                g.drawLine(sliderArea.getX(), y, sliderArea.getRight(), y, 0.5f);
            }
        }

    private:
        void timerCallback() override
        {
            if (! processor.pullNextFifoBlock(spectrumBuffer.data(), PluginProcessor::fftSize))
                return;

            juce::FloatVectorOperations::clear(fftData.data(), (int)fftData.size());
            std::copy(spectrumBuffer.begin(), spectrumBuffer.begin() + PluginProcessor::fftSize, fftData.begin());
            window.multiplyWithWindowingTable(fftData.data(), PluginProcessor::fftSize);
            fft.performFrequencyOnlyForwardTransform(fftData.data());

            auto area = getLocalBounds().toFloat().reduced(8, 6);
            path.clear();
            pathPeak.clear();
            auto toY = [&](float magDb)
            {
                magDb = juce::jlimit(-12.0f, 12.0f, magDb);
                float norm = (magDb + 12.0f) / 24.0f; // 0..1
                return area.getBottom() - norm * area.getHeight();
            };
            const int numBins = PluginProcessor::fftSize / 2;
            const float colWidth = area.getWidth() / (float)NUMBANDS;

            auto freqToX = [&](float freqHz)
            {
                const float f = juce::jlimit(20.0f, 20000.0f, freqHz);
                const float logF = std::log10(f);
                if (logF <= logBands[0])
                    return area.getX() + 0.5f * colWidth;
                if (logF >= logBands[NUMBANDS - 1])
                    return area.getX() + ((float)NUMBANDS - 0.5f) * colWidth;
                int k = 0;
                while (k < NUMBANDS - 1 && !(logF >= logBands[k] && logF <= logBands[k + 1]))
                    ++k;
                const float t = (logF - logBands[k]) / (logBands[k + 1] - logBands[k]);
                const float u = (float)k + t + 0.5f; // center-of-band mapping
                return area.getX() + u * colWidth;
            };

            // Update peak-hold with gentle decay
            const float decay = 0.96f;
            for (int i = 0; i < numBins; ++i)
            {
                float mag = fftData[i];
                float magDb = juce::Decibels::gainToDecibels(mag + 1.0e-6f);
                // peak update
                peakDb[i] = juce::jmax(magDb, peakDb[i] * decay);
            }
            
            // Calculate individual band levels for meters
            const double sampleRate = processor.getSampleRate();
            for (int band = 0; band < NUMBANDS; ++band)
            {
                float bandLevel = -80.0f; // Start with silence
                
                // Calculate frequency range for this band
                float centerFreq = eqFrequencies[band];
                float bandwidth = centerFreq * 0.23f; // Q factor approximation
                float lowFreq = centerFreq - bandwidth * 0.5f;
                float highFreq = centerFreq + bandwidth * 0.5f;
                
                // Convert to bin indices
                int lowBin = (int)(lowFreq * PluginProcessor::fftSize / sampleRate);
                int highBin = (int)(highFreq * PluginProcessor::fftSize / sampleRate);
                lowBin = juce::jlimit(1, numBins - 1, lowBin);
                highBin = juce::jlimit(1, numBins - 1, highBin);
                
                // Find peak level in this frequency range
                for (int bin = lowBin; bin <= highBin; ++bin)
                {
                    float mag = fftData[bin];
                    float magDb = juce::Decibels::gainToDecibels(mag + 1.0e-6f);
                    bandLevel = juce::jmax(bandLevel, magDb);
                }
                
                // Apply smoothing to band levels and clamp to hardware range
                const float smoothing = 0.8f;
                bandLevel = juce::jlimit(-15.0f, 15.0f, bandLevel);
                bandLevels[band] = bandLevels[band] * smoothing + bandLevel * (1.0f - smoothing);
            }

            bool started = false;
            bool startedPeak = false;
            
            // Smoothing parameters for better visual quality
            const int smoothingFactor = 4; // Reduce resolution for smoother curves
            const int skipBins = juce::jmax(1, (int)(numBins / (area.getWidth() * smoothingFactor)));
            
            // Clear and reuse pre-allocated vectors for better performance
            smoothedData.clear();
            smoothedPeakData.clear();
            smoothedX.clear();
            
            for (int i = 1; i < numBins; i += skipBins)
            {
                // Apply local averaging for smoother curves
                float sum = 0.0f, peakSum = 0.0f;
                int count = 0;
                
                for (int j = i; j < juce::jmin(i + skipBins, numBins); ++j)
                {
                    const float magDb = fftData[j] > 0.0f ? juce::Decibels::gainToDecibels(fftData[j]) : -80.0f;
                    
                    sum += magDb;
                    peakSum += peakDb[j];
                    count++;
                }
                
                if (count > 0)
                {
                    const float avgFreq = (float)i * (float)sampleRate / (float)PluginProcessor::fftSize;
                    smoothedData.push_back(sum / count);
                    smoothedPeakData.push_back(peakSum / count);
                    smoothedX.push_back(freqToX(avgFreq));
                }
            }
            
            // Build smooth paths using quadratic curves
            for (size_t i = 0; i < smoothedData.size(); ++i)
            {
                const float x = smoothedX[i];
                const float y = toY(smoothedData[i]);
                const float yp = toY(smoothedPeakData[i]);
                
                if (!started)
                {
                    path.startNewSubPath(x, y);
                    started = true;
                }
                else
                {
                    // Use quadratic curves for smoother appearance
                    if (i > 0 && i < smoothedData.size() - 1)
                    {
                        const float prevX = smoothedX[i-1];
                        const float prevY = toY(smoothedData[i-1]);
                        
                        // Create smooth curve through three points
                        const float cpX = (prevX + x) * 0.5f;
                        const float cpY = (prevY + y) * 0.5f;
                        path.quadraticTo(cpX, cpY, x, y);
                    }
                    else
                    {
                        path.lineTo(x, y);
                    }
                }
                
                if (!startedPeak)
                {
                    pathPeak.startNewSubPath(x, yp);
                    startedPeak = true;
                }
                else
                {
                    // Smooth peak curves too
                    if (i > 0 && i < smoothedPeakData.size() - 1)
                    {
                        const float prevX = smoothedX[i-1];
                        const float prevYp = toY(smoothedPeakData[i-1]);
                        
                        const float cpX = (prevX + x) * 0.5f;
                        const float cpY = (prevYp + yp) * 0.5f;
                        pathPeak.quadraticTo(cpX, cpY, x, yp);
                    }
                    else
                    {
                        pathPeak.lineTo(x, yp);
                    }
                }
            }
            
            // Only repaint if there's a significant change in the spectrum
            float currentMaxMagnitude = 0.0f;
            for (const auto& mag : smoothedData)
                currentMaxMagnitude = juce::jmax(currentMaxMagnitude, std::abs(mag));
            
            const float threshold = 0.5f; // dB threshold for significant change
            if (std::abs(currentMaxMagnitude - lastMaxMagnitude) > threshold)
            {
                lastMaxMagnitude = currentMaxMagnitude;
                repaint();
            }
        }

        PluginProcessor& processor;
        juce::dsp::WindowingFunction<float> window;
        juce::dsp::FFT fft { PluginProcessor::fftOrder };
        std::vector<float> spectrumBuffer;
        std::array<float, PluginProcessor::fftSize * 2> fftData {};
        std::array<float, PluginProcessor::fftSize> peakDb { };
        float logBands[NUMBANDS] {};
        juce::Path path;
        juce::Path pathPeak;
        
        // Pre-allocated vectors for better performance
        std::vector<float> smoothedData;
        std::vector<float> smoothedPeakData;
        std::vector<float> smoothedX;
        
        // Individual band levels for meter display
        std::array<float, NUMBANDS> bandLevels {};
        
        // Performance optimization: track last update to avoid unnecessary repaints
        float lastMaxMagnitude = 0.0f;
    };

    SpectrumComponent spectrum { processorRef };
    
    std::unique_ptr<juce::FileChooser> chooser;
        
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GraphicEqPluginEditor)
};
