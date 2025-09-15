#pragma once

#include "PluginProcessor.h"

class LookAndFeel_Dark : public juce::LookAndFeel_V4
{
public:
    LookAndFeel_Dark()
    {        
        setColour (juce::Slider::thumbColourId, juce::Colour(0xffFFD700)); // Gold handles
        setColour (juce::Slider::trackColourId, juce::Colour(0xff2A2A2A)); // Dark track
        setColour (juce::Slider::backgroundColourId, juce::Colour(0xff1A1A1A)); // Very dark background
        setColour (juce::Label::textColourId, juce::Colour(0xffCCCCCC)); // Light grey text
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour(0xff2A2A2A));
        setColour (juce::TextButton::buttonColourId, juce::Colour(0xff3A3A3A));
        
        // Additional colors for vintage EQ styling
        setColour (juce::Slider::rotarySliderFillColourId, juce::Colour(0xffFFD700));
        setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff2A2A2A));
        
        // Button colors
        setColour (juce::TextButton::buttonColourId, juce::Colour(0xff3A3A3A));
        setColour (juce::TextButton::textColourOffId, juce::Colour(0xffCCCCCC));
        setColour (juce::TextButton::textColourOnId, juce::Colour(0xffFFD700));
        
        // Toggle button colors
        setColour (juce::ToggleButton::tickColourId, juce::Colour(0xffFFD700));
        setColour (juce::ToggleButton::textColourId, juce::Colour(0xffCCCCCC));
    }
    
    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                         float sliderPos, float minSliderPos, float maxSliderPos,
                         const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearVertical)
        {
            auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
            
            // Draw the rail (track) like hardware EQ - centered and recessed
            auto railWidth = bounds.getWidth() * 0.15f; // Narrower rail like hardware
            auto railArea = bounds.withSizeKeepingCentre(railWidth, bounds.getHeight() - 20);
            
            // Rail background - recessed like hardware
            g.setColour(juce::Colour(0xff0A0A0A));
            g.fillRoundedRectangle(railArea, railWidth * 0.5f);
            
            // Inner shadow for recessed effect
            g.setColour(juce::Colour(0xff000000).withAlpha(0.8f));
            g.drawRoundedRectangle(railArea, railWidth * 0.5f, 1.0f);
            
            // Outer highlight for recessed look
            g.setColour(juce::Colour(0xff333333).withAlpha(0.6f));
            g.drawRoundedRectangle(railArea.expanded(1), railWidth * 0.5f + 1, 1.0f);
            
            // Draw the handle like hardware EQ
            float sliderPosNormalized = (sliderPos - minSliderPos) / (maxSliderPos - minSliderPos);
            float handleY = railArea.getBottom() - sliderPosNormalized * railArea.getHeight();
            auto handleArea = juce::Rectangle<float>(bounds.getCentreX() - bounds.getWidth() * 0.35f,
                                                   handleY - 8, bounds.getWidth() * 0.7f, 16);
            
            // Handle shadow
            g.setColour(juce::Colour(0xff000000).withAlpha(0.6f));
            g.fillRoundedRectangle(handleArea.translated(1, 1), 3.0f);
            
            // Handle main body - black like hardware
            g.setColour(juce::Colour(0xff1A1A1A));
            g.fillRoundedRectangle(handleArea, 3.0f);
            
            // Handle border
            g.setColour(juce::Colour(0xff333333));
            g.drawRoundedRectangle(handleArea, 3.0f, 1.0f);
            
            // White indicator line like hardware
            g.setColour(juce::Colour(0xffFFFFFF));
            g.drawLine(handleArea.getCentreX(), handleArea.getY() + 2, 
                      handleArea.getCentreX(), handleArea.getBottom() - 2, 1.0f);
            
            // Small white dot on handle like hardware
            g.setColour(juce::Colour(0xffFFFFFF));
            g.fillEllipse(handleArea.getCentreX() - 1, handleArea.getCentreY() - 1, 2, 2);
        }
        else
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        }
    }
    
    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                            bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f, 0.5f);
        
        // Button shadow for 3D effect
        g.setColour(juce::Colour(0xff000000).withAlpha(0.4f));
        g.fillRoundedRectangle(bounds.translated(2, 2), 4.0f);
        
        // Button background with 3D gradient
        juce::ColourGradient buttonGradient(
            shouldDrawButtonAsDown ? juce::Colour(0xff2A2A2A) : juce::Colour(0xff3A3A3A),
            bounds.getX(), bounds.getY(),
            shouldDrawButtonAsDown ? juce::Colour(0xff1A1A1A) : juce::Colour(0xff2A2A2A),
            bounds.getX(), bounds.getBottom(),
            false
        );
        g.setGradientFill(buttonGradient);
        g.fillRoundedRectangle(bounds, 4.0f);
        
        // Outer highlight
        g.setColour(juce::Colour(0xff555555).withAlpha(0.6f));
        g.drawRoundedRectangle(bounds, 4.0f, 1.0f);
        
        // Inner shadow
        g.setColour(juce::Colour(0xff000000).withAlpha(0.3f));
        g.drawRoundedRectangle(bounds.reduced(1), 3.0f, 1.0f);
        
        // Top highlight for 3D effect
        g.setColour(juce::Colour(0xffFFFFFF).withAlpha(0.2f));
        g.fillRoundedRectangle(bounds.reduced(1).withHeight(bounds.getHeight() * 0.4f), 3.0f);
        
        // Active state highlight
        if (shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown)
        {
            g.setColour(juce::Colour(0xffFFD700).withAlpha(0.4f));
            g.fillRoundedRectangle(bounds.reduced(2), 2.0f);
        }
    }
    
    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto font = getTextButtonFont(button, button.getHeight());
        g.setFont(font);
        g.setColour(button.findColour(button.getToggleState() ? juce::TextButton::textColourOnId
                                                              : juce::TextButton::textColourOffId)
                           .withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f));

        auto yIndent = juce::jmin(4, button.proportionOfHeight(0.3f));
        auto cornerSize = juce::jmin(button.getHeight(), button.getWidth()) / 2;

        auto fontHeight = juce::roundToInt(font.getHeight() * 0.6f);
        auto leftIndent = juce::jmin(fontHeight, 2 + cornerSize / (button.isConnectedOnLeft() ? 4 : 2));
        auto rightIndent = juce::jmin(fontHeight, 2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
        auto textWidth = button.getWidth() - leftIndent - rightIndent;

        if (textWidth > 0)
            g.drawFittedText(button.getButtonText(),
                           leftIndent, yIndent, textWidth, button.getHeight() - yIndent * 2,
                           juce::Justification::centred, 2);
    }
};
