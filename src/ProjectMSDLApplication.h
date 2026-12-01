#pragma once

#include <Poco/Util/Application.h>
#include <Poco/Util/MapConfiguration.h>
#include <Poco/Util/PropertyFileConfiguration.h>

class ProjectMSDLApplication : public Poco::Util::Application
{
public:
    ProjectMSDLApplication();

    const char* name() const override;

    /**
     * @brief Returns the instance of the projectMSDL application.
     * @return The instance of the projectMSDL application.
     */
    static ProjectMSDLApplication& instance();

    /**
     * @brief Returns the user configuration layer.
     * @return The configuration instance which stores the settings for the current user.
     */
    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> UserConfiguration();

    /**
     * @brief Saves the user configuration layer (all current settings) to the user's settings file.
     * Used by "Save Settings" in the settings window and by the remote control.
     * @return true if saved.
     */
    bool SaveUserConfiguration();

    /**
     * @brief Returns the command line override map.
     * @return The properties file instance which stores the UI settings.
     */
    Poco::AutoPtr<Poco::Util::MapConfiguration> CommandLineConfiguration();

    /**
     * @brief Returns a standalone copy of the default configuration file (projectMSDL.properties).
     * Used by the settings window to tell whether a user setting differs from the value it would
     * fall back to. Empty if no default configuration file was found.
     */
    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> DefaultConfiguration();

    /**
     * @brief Returns the full path of the loaded default configuration file, or an empty string if none was found.
     */
    const std::string& DefaultConfigurationPath() const;

    /**
     * @brief Returns the directory for per-user data (user settings, UI layout, favorites and log), with a trailing separator.
     *
     * Normally this is "projectM/" in the OS config dir (e.g. %APPDATA%\projectM\ on Windows). In portable mode,
     * enabled by putting a file named "portable.txt" next to the executable, it is the "userdata/" folder next to
     * the executable instead, so the whole installation can be moved or copied as one folder.
     */
    const std::string& UserDataDir() const;

    /**
     * @brief Returns true if portable mode is enabled, see UserDataDir().
     */
    bool Portable() const;

    /**
     * @brief Returns false if settings and favorites can't be saved, e.g. because the portable app was
     *        unpacked into a read-only folder. The app still runs, but changes are lost on exit.
     */
    bool UserDataWritable() const;

protected:
    void initialize(Application& self) override;

    void uninitialize() override;

    void defineOptions(Poco::Util::OptionSet& options) override;

    int main(const std::vector<std::string>& args) override;

    /**
     * @brief Display help and exit.
     * @param name Unused.
     * @param value Unused.
     */
    void DisplayHelp(const std::string& name, const std::string& value);

    void ListAudioDevices(const std::string& name, const std::string& value);

    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> _userConfiguration{
        new Poco::Util::PropertyFileConfiguration()}; //!< The current user's configuration, used to store/reset changes made in the UI's settings dialog.
    Poco::AutoPtr<Poco::Util::MapConfiguration> _commandLineOverrides{
        new Poco::Util::MapConfiguration()}; //!< Map configuration with overrides set by command line arguments.
    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> _defaultConfiguration{
        new Poco::Util::PropertyFileConfiguration()}; //!< Standalone copy of the default configuration file, see DefaultConfiguration().
    std::string _defaultConfigurationPath; //!< Path of the loaded default configuration file.
    std::string _userDataDir; //!< Per-user data directory, see UserDataDir().
    bool _portable{false}; //!< True if portable mode is enabled, see UserDataDir().
    bool _userDataWritable{true}; //!< False if the user data directory can't be written, see UserDataWritable().
};
