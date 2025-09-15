#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

#if (MSVC)
#include "ipps.h"
#endif

#include <juce_dsp/juce_dsp.h>
#include "LookAndFeelEq31.h"

#define NUMBANDS 31

#include "Noise.h"

// 31-band standard ISO frequencies
static const float eqFrequencies[NUMBANDS] = {
     20,  25,  31.5,  40,  50,  63,  80, 100, 125, 160, 200,
    250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500,
    3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000
};

using namespace juce::dsp;

class PinkNoise;
class WhiteNoise;

typedef ProcessorDuplicator<IIR::Filter<float>, IIR::Coefficients<float>> filter;

class RackEqSlider : public juce::Slider
{
public:
    //---------------------------------------------
    // RACK EQ SLIDER
    //---------------------------------------------
    RackEqSlider()
    {
        setSliderStyle(juce::Slider::LinearVertical);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setRange(-15.0, 15.0, 0.1); // Hardware range like dbx iEQ-31
        setValue(0.0);
        setDoubleClickReturnValue(true, 0.0f);
        
        base = juce::Colour(0xff1A1A1A); // Black like hardware
    }
    
    void markSliderCorrect(bool isCorrect)
    {
        if(isCorrect)
            base = juce::Colours::green;
        else
            base = juce::Colour(0xffFFD700);
    }
        
    void setBandIndex(int i) { bandIndex = i; }
private:
    int bandIndex = 0;
    juce::Colour base;
};

class PluginProcessor : public juce::AudioProcessor,
                        public juce::Slider::Listener,
                        public juce::Button::Listener,
                        public juce::ChangeBroadcaster
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
        
    std::array<RackEqSlider, NUMBANDS> sliders;
    std::array<filter, NUMBANDS> filters;
    
    // Spectrum capture API (single-producer in processBlock, single-consumer in UI)
    static constexpr int fftOrder = 11; // 2048
    static constexpr int fftSize  = 1 << fftOrder;
    
    // Copies a block-sized slice of the current FIFO into dest if available
    bool pullNextFifoBlock(float* dest, int numSamples);
    
    // Audio file playback methods
    void loadAudioFile(const juce::File& file);
    void clearAudioFile();
    bool hasAudioFile() const { return audioFileBuffer.getNumSamples() > 0; }
    juce::String getLoadedFileName() const { return loadedFileName; }
    double getFileDuration() const { return fileDuration; }
    void setLooping(bool shouldLoop) { isLooping = shouldLoop; }
    void resetPlaybackPosition() { audioFilePosition = 0; }
    double getPlaybackProgress() const 
    { 
        return audioFileBuffer.getNumSamples() > 0 ? 
            (double)audioFilePosition / (double)audioFileBuffer.getNumSamples() : 0.0; 
    }
    
private:
    void sliderValueChanged (juce::Slider* slider) override;
    
    void buttonClicked (juce::Button* button) override;
    void buttonStateChanged (juce::Button* button) override;
    
    void randomGain(float dB);
    
    void runQuiz(bool quizStarted, float dB=0.0f);

    // FIFO for spectrum capture (mono)
    std::array<float, fftSize> fifoBuffer {};
    int fifoWriteIndex = 0;
    std::atomic<bool> fifoReady { false };
    
    juce::String input = "Input";
    
    std::unique_ptr<PinkNoise> pinkNoise;
    std::unique_ptr<WhiteNoise> whiteNoise;
    
    // Audio file playback
    juce::AudioBuffer<float> audioFileBuffer;
    int audioFilePosition = 0;
    bool isLooping = true;
    juce::String loadedFileName;
    double fileDuration = 0.0;
    
    const float qFactor = 4.318f;
    
    RackEqSlider* correctSlider = nullptr;
    bool quizIsRunning = false;
    int randomFilterID = 0;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
    
};
