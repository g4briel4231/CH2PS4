#pragma once
#include "common.hpp"

namespace ch {
struct Settings {
    bool repair_harm2 = true;
    S magma_mode = "try";
    S output_format = "gp4";
    bool keep_work = false;
    S work_directory;
    S output_directory;
    bool remember_last_directory = true;
    S last_input_directory;
};

// UTF-8 INI, case-insensitive section/key names, strict known values.
// Missing files use defaults. Malformed existing files are not overwritten.
S valid_output_format(const S& value);
P settings_path();
Settings load_settings(const P& file);
void save_settings(const P& file, const Settings& settings);
P settings_directory(const P& file, const S& value);
P configured_work_directory(const P& file, const Settings& settings);

struct ConversionPreferences {
    bool repair_harm2 = true;
    S magma_mode = "try";
    S output_format = "gp4";
    std::optional<P> keep_work;
};
ConversionPreferences resolve_preferences(const Settings& settings, const P& file,
    std::optional<bool> repair = {}, Opt magma = {}, std::optional<P> work = {},
    bool no_keep = false);
V gui_convert_args(const P& input, const P& output, const S& shortname,
                   const Settings& settings, const P& config_file);

// Windows CRT argument quoting, independent of Win32 for unit testing.
std::wstring quote_windows_arg(const std::wstring& arg);
}
