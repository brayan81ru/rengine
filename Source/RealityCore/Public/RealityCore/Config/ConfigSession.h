#pragma once

#include <filesystem>
#include <memory>

namespace reality::core
{

class CVarRegistry;
class LogCategoryCVars;
class ScalabilityController;
struct ConfigSessionDesc;

// Owns the startup and shutdown order of the configuration.
//
// Startup, in the constructor:
//   1. Project layer from its file.
//   2. User layer from its file.
//   3. CommandLine layer from the arguments.
//   4. LogCategoryCVars, which applies the log levels loaded above.
//   5. ScalabilityController, which applies the profile loaded above.
// The precedence comes from CVarLayer, not from this order; what matters is that 4 and 5 are created
// with the three layers loaded. A CVar registered later receives its values when it registers.
//
// Shutdown, in the destructor: SaveUser, then destroys 5 and 4. It saves first because
// CVarIniFile::Save only removes the entries of CVars that are still registered.
//
// Errors never prevent the startup; they are logged:
// - Missing Project or Scalability file: warning. The layer is left as it is, or the profiles are
//   empty. A missing User file is normal on the first run and is not logged.
// - Unreadable file: as if missing, plus what SaveUser says about the User file.
// - Malformed lines, options and values: skipped, see CVarIniFile, CVarCommandLine and CVarRegistry.
// Messages of steps 1 to 3 use the log levels from before the session.
//
// Ownership: the application owns it, and it owns the objects of steps 4 and 5.
// Lifetime: one per registry, which must outlive it. Create it in main, after static initialization
// and before the systems that read CVars; destroy it after them and before removing the log sinks.
// Threads: belongs to the thread that calls CVarRegistry::DispatchChanges, the Game Thread. The
// constructor, the destructor and SaveUser block on file access. It never calls DispatchChanges:
// callbacks subscribed before the session run in the first call made by the application.
class ConfigSession
{
public:
    ConfigSession(CVarRegistry& registry, const ConfigSessionDesc& desc);
    ~ConfigSession();

    ConfigSession(const ConfigSession&) = delete;
    ConfigSession& operator=(const ConfigSession&) = delete;

    // Writes the User layer to its file, including changes not dispatched yet. Values of the
    // CommandLine and Runtime layers are never saved. Does not touch the file if nothing changed.
    //
    // Call it when the user accepts new settings, so that a crash does not lose them, and at the
    // start of the shutdown: a value removed with CVarRegistry::Clear stays in the file if its CVar
    // is unregistered before saving.
    //
    // Returns true if the file is up to date or there is no User file in use. Returns false, and
    // logs an error, if it cannot be written or if it existed but was Unreadable at startup: the
    // layer does not know its contents, so saving would delete the user's settings. That lasts for
    // the whole session, even if the file becomes readable.
    //
    // If two processes share the file, the last one to save wins.
    [[nodiscard]] bool SaveUser();

    // Valid while the session exists.
    ScalabilityController& GetScalability() noexcept { return *m_scalability; }
    const ScalabilityController& GetScalability() const noexcept { return *m_scalability; }

private:
    CVarRegistry& m_registry;
    std::filesystem::path m_userFile;
    bool m_canSaveUser = true; // false if the User file was Unreadable at startup.

    // Declaration order matters: they are destroyed in reverse order of creation.
    std::unique_ptr<LogCategoryCVars> m_logCategoryCVars;
    std::unique_ptr<ScalabilityController> m_scalability;
};

} // namespace reality::core
