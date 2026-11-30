#include "gtksettings.h"

#include <filesystem>

#include "base/file.h"
#include "base/paths.h"
#include "base/strings.h"
#include "base/url.h"
#include "common/gsettings_keyfile.h"
#include "log.h"

using namespace cutefish::base;
using namespace cutefish::base::strings;
namespace gsettings = cutefish::core::gsettings;
namespace fs = std::filesystem;

static std::string gtk3SettingsIniPath()
{
    return paths::configHome() + "/gtk-3.0/settings.ini";
}

static std::string gtkFontName(const GtkSettings &gtk)
{
    return gtk.fontFamily + ' ' + number(gtk.fontPointSize, 'g', -1);
}

static bool usesSubpixel(const GtkSettings &gtk)
{
    return gtk.fontAntialias && gtk.fontRgba != "none";
}

static std::string gtkThemeName(const GtkSettings &gtk)
{
    // No Cutefish GTK theme ships; Adwaita's dark variant is what gtk-theme can switch to.
    return gtk.darkMode ? "Adwaita-dark" : "Adwaita";
}

// GLib's keyfile escapes, as g_key_file_set_string() writes them. GTK reads settings.ini with
// GKeyFile, so the QSettings dialect of base::Settings would reach it as part of the value: a
// quoted "close,minimize,maximize:" names no close button.
static std::string keyfileString(const std::string &value)
{
    std::string escaped;
    bool leadingSpace = true;
    for (const char c : value) {
        if (c == ' ' && leadingSpace) {
            escaped += "\\s";
            continue;
        }
        leadingSpace = false;
        if (c == '\\')
            escaped += "\\\\";
        else if (c == '\n')
            escaped += "\\n";
        else if (c == '\t')
            escaped += "\\t";
        else if (c == '\r')
            escaped += "\\r";
        else
            escaped += c;
    }
    return escaped;
}

static std::string keyfileBool(bool value)
{
    return value ? "true" : "false";
}

std::string gtkSettingsIni(const GtkSettings &gtk)
{
    std::string ini = "[Settings]\n";
    const auto add = [&ini](const char *key, const std::string &value) {
        ini += std::string(key) + '=' + value + '\n';
    };
    add("gtk-application-prefer-dark-theme", keyfileBool(gtk.darkMode));
    add("gtk-cursor-theme-name", keyfileString(gtk.cursorTheme));
    add("gtk-cursor-theme-size", number(gtk.cursorSize));
    add("gtk-decoration-layout", keyfileString("close,minimize,maximize:"));
    add("gtk-enable-animations", keyfileBool(gtk.animations));
    add("gtk-font-name", keyfileString(gtkFontName(gtk)));
    add("gtk-icon-theme-name", keyfileString(gtk.iconTheme));
    add("gtk-theme-name", keyfileString(gtkThemeName(gtk)));
    add("gtk-xft-antialias", gtk.fontAntialias ? "1" : "0");
    add("gtk-xft-hinting", gtk.fontHintStyle != "hintnone" ? "1" : "0");
    add("gtk-xft-hintstyle", keyfileString(gtk.fontHintStyle));
    add("gtk-xft-rgba", keyfileString(usesSubpixel(gtk) ? gtk.fontRgba : std::string("none")));
    return ini;
}

void writeGtkSettings(const GtkSettings &gtk)
{
    const std::string fontName = gtkFontName(gtk);
    const std::string gtkTheme = gtkThemeName(gtk);
    const bool subpixel = usesSubpixel(gtk);

    // Only GTK clients on Xwayland still read this, for every key the compositor's XSETTINGS
    // leaves out. On Wayland the keyfile below overrides every key the schema covers. The whole
    // file is ours; an unchanged one is left alone.
    const std::string iniPath = gtk3SettingsIniPath();
    const std::string ini = gtkSettingsIni(gtk);
    if (file::read(iniPath) != ini && !file::writeAtomically(iniPath, ini))
        CF_WARNING(services::log()) << "Cannot write" << iniPath;

    // GTK on Wayland ignores settings.ini for keys the schema covers and picks up keyfile
    // changes through GLib's file monitor.
    gsettings::writeGroup("org/gnome/desktop/interface", {
            {"font-name", fontName},
            {"font-antialiasing",
             std::string(!gtk.fontAntialias ? "none" : subpixel ? "rgba" : "grayscale")},
            // The schema's nicks are fontconfig's hintstyle constants without "hint".
            {"font-hinting", gtk.fontHintStyle.size() > 4 ? gtk.fontHintStyle.substr(4) : std::string()},
            {"font-rgba-order", subpixel ? gtk.fontRgba : std::string("rgb")},
            // "automatic" makes GTK 4 ignore the three keys above.
            {"font-rendering", std::string("manual")},
            {"gtk-theme", gtkTheme},
            {"color-scheme", std::string(gtk.darkMode ? "prefer-dark" : "default")},
            {"icon-theme", gtk.iconTheme},
            {"cursor-theme", gtk.cursorTheme},
            {"cursor-size", gtk.cursorSize},
            {"enable-animations", gtk.animations},
    });
    gsettings::writeGroup("org/gnome/desktop/wm/preferences", {
            {"button-layout", std::string("close,minimize,maximize:")},
    });
}

static void ensureGtkCssImport(const std::string &gtkDir)
{
    const std::string importLine =
            "@import url(\"" + url::fromLocalFile(CUTEFISH_GTK_CSS_DIR "/" + gtkDir + ".css") + "\");";

    std::string path = paths::configHome() + '/' + gtkDir + "/gtk.css";
    // Write through a symlinked gtk.css (dotfile managers) instead of replacing the link.
    std::error_code error;
    if (fs::is_symlink(path, error) && fs::exists(path, error)) {
        const fs::path target = fs::canonical(path, error);
        if (!error)
            path = target.string();
    }

    std::vector<std::string> lines;
    if (const auto contents = file::read(path))
        lines = split(*contents, '\n');
    while (!lines.empty() && lines.back().empty())
        lines.pop_back();

    // GTK drops an @import that follows any rule, so ours has to lead the file. Rewriting an
    // unchanged file would make every running GTK client reload its styles.
    if (!lines.empty() && lines.front() == importLine)
        return;
    std::erase(lines, importLine);
    lines.insert(lines.begin(), importLine);

    if (!file::writeAtomically(path, join(lines, "\n") + "\n"))
        CF_WARNING(services::log()) << "Cannot write" << path;
}

void ensureGtkCssImports()
{
    ensureGtkCssImport("gtk-3.0");
    ensureGtkCssImport("gtk-4.0");
}
