#pragma once

#include "FileChooser.h"

#include <Poco/Util/MapConfiguration.h>
#include <Poco/Util/PropertyFileConfiguration.h>

#include <string>
#include <utility>
#include <vector>

class AudioCapture;
class ProjectMGUI;

class SettingsWindow
{
public:
    SettingsWindow() = delete;

    explicit SettingsWindow(ProjectMGUI& gui);

    /**
     * @brief Displays the settings window.
     */
    void Show();

    /**
     * @brief Called after the settings were saved elsewhere (remote control), clears the "not saved" mark.
     */
    void SettingsSaved();

    /**
     * @brief Draws the settings window.
     */
    void Draw();

private:
    /**
     * @brief Draws the settings tab.
     */
    void DrawProjectMSettingsTab();

    /**
     * @brief Draws the window/rendering settings tab.
     */
    void DrawWindowSettingsTab();

    /**
     * @brief Draws the audio settings tab.
     */
    void DrawAudioSettingsTab();

    /**
     * @brief Draws the effects (mirror, zoom) and Spout output settings tab.
     */
    void DrawEffectsSettingsTab();

    /**
     * @brief Draws the remote control settings tab.
     */
    void DrawRemoteSettingsTab();

    /**
     * @brief Displays a masked text input. The value is stored when the input loses focus or Enter is pressed.
     * @param property The property name in the config.
     */
    void PasswordSetting(const std::string& property);

    /**
     * @brief Displays one checkbox per transition effect (projectM.transitionEffects).
     */
    void TransitionEffectsSetting();

    /**
     * @brief Draws the help tab.
     */
    void DrawHelpTab() const;

    /**
     * @brief Displays the save button.
     */
    void SaveButton();

    /**
     * @brief Displays a setting name laben and shows a tooltip if hovered.
     * @param label The label text.
     * @param tooltipText The tooltip displayed when hovering the setting name.
     */
    void LabelWithTooltip(const std::string& label, const std::string& tooltipText);

    /**
     * @brief Displays an editable path field, with a directory chooser button.
     * @param property The property name in the config.
     */
    void PathSetting(const std::string& property);

    /**
     * @brief Displays a checkbox.
     * @param property The property name in the config.
     * @param defaultValue Default value for the property if not set.
     */
    void BooleanSetting(const std::string& property, bool defaultValue);

    /**
     * @brief Displays number input box(es) with an Apply button to set an integer min/max value.
     * @param property The property name in the config.
     * @param defaultValue Default value for the property if not set.
     * @param min Minimum value.
     * @param max Maximum value.
     */
    void IntegerSetting(const std::string& property, int defaultValue, int min, int max);

    /**
     * @brief Displays number input box(es) with an Apply button to set two integer min/max values.
     * @param property1 The first property name in the config.
     * @param property2 The second property name in the config.
     * @param defaultValue1 Default value for the first property if not set.
     * @param defaultValue2 Default value for the second property if not set.
     * @param min Minimum value.
     * @param max Maximum value.
     */
    void IntegerSettingVec(const std::string& property1, const std::string& property2,
                           int defaultValue1, int defaultValue2,
                           int min, int max);

    /**
     * @brief Displays number input box(es) with an Apply button to set a double min/max value.
     * @param property The property name in the config.
     * @param defaultValue Default value for the property if not set.
     * @param min Minimum value.
     * @param max Maximum value.
     */
    void DoubleSetting(const std::string& property, double defaultValue, double min, double max);

    /**
     * @brief Displays a drop-down list to choose one of several values.
     * @param property The property name in the config.
     * @param defaultValue Default value for the property if not set.
     * @param choices Pairs of (value stored in the config, label shown in the list).
     */
    void ChoiceSetting(const std::string& property, const std::string& defaultValue,
                       const std::vector<std::pair<std::string, std::string>>& choices);

    /**
     * @brief Displays a checkbox to override the window startup position, and if this is selected, displays two sliders.
     */
    void WindowPositionSetting();

    /**
     * @brief Displays a combobox with available audio devices.
     */
    void AudioDeviceSetting();

    /**
     * @brief Displays a reset button if a property differs from its fallback value, and removes the property(s) from the user config if clicked.
     * @param property1 First property to reset.
     * @param defaultValue1 Built-in default of the first property, used if the default config file doesn't set it.
     * @param property2 Optional second property to reset.
     * @param defaultValue2 Built-in default of the second property.
     * @return true if the button was pressed, false otherwise.
     */
    bool ResetButton(const std::string& property1, const std::string& defaultValue1,
                     const std::string& property2 = "", const std::string& defaultValue2 = "");

    /**
     * @brief Returns the value a property falls back to without a user setting: the default config file's value, or the built-in default.
     */
    std::string FallbackValue(const std::string& property, const std::string& defaultValue) const;

    /**
     * @brief Returns true if the user config sets the property to a value different from its fallback value.
     */
    bool IsModified(const std::string& property, const std::string& defaultValue) const;

    /**
     * @brief Stores a value in the user config, or removes the property if the value equals its fallback value.
     * This way, changing a setting back to its original value makes the Reset button disappear again.
     */
    void StoreSetting(const std::string& property, const std::string& value, const std::string& defaultValue);

    /**
     * @brief Displays a red note and a tooltip when hovered explaining the setting can't be changed now.
     */
    void OverriddenSettingMarker();

    /**
     * @brief Displays a note below a settings table explaining that settings marked with * apply on restart.
     */
    static void StartupOnlyNote();

    ProjectMGUI& _gui; //!< The GUI subsystem.
    AudioCapture& _audioCapture; //!< The audio capture subsystem.

    bool _visible{false}; //!< Window visibility flag.
    bool _changed{false}; //!< true if the user changed any setting since the last save.

    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> _userConfiguration; //!< User settings. All changes are written here.
    Poco::AutoPtr<Poco::Util::MapConfiguration> _commandLineConfiguration;
    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> _defaultConfiguration; //!< Standalone copy of the default config file, for fallback values.
    Poco::Util::AbstractConfiguration* _effectiveConfiguration{nullptr}; //!< Layered app config (command line, user settings, default config file). Used to display the values actually in effect.

    FileChooser _pathChooser{FileChooser::Mode::Directory}; //!< The file chooser dialog to select preset and texture paths.

};
