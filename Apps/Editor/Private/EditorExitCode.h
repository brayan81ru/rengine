#pragma once

namespace reality::editorapp
{

// What the process returns.
enum class EditorExitCode : int
{
    Success = 0,
    Failure = 1, // Also with errors of the validation layers, or if --screenshot or --scene could not be done.
    InvalidArguments = 2,
    Unsupported = 77, // No display or no suitable GPU. As in Sandbox: CTest takes it as a skipped test.
};

} // namespace reality::editorapp
