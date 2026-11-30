// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "appearance/gtksettings.h"

#include <glib.h>
#include <gtest/gtest.h>

#include <memory>
#include <optional>

// GTK reads settings.ini with GKeyFile, so what GLib parses is what GTK gets.
class GtkSettingsIni
{
public:
    explicit GtkSettingsIni(const GtkSettings &settings)
        : m_text(gtkSettingsIni(settings))
    {
        m_parsed = g_key_file_load_from_data(m_keyFile.get(), m_text.data(), m_text.size(),
                                             G_KEY_FILE_NONE, nullptr);
    }

    const std::string &text() const { return m_text; }
    bool parsed() const { return m_parsed; }

    std::optional<std::string> string(const char *key) const
    {
        gchar *value = g_key_file_get_string(m_keyFile.get(), "Settings", key, nullptr);
        if (!value)
            return std::nullopt;
        std::string result(value);
        g_free(value);
        return result;
    }
    std::optional<int> integer(const char *key) const
    {
        GError *error = nullptr;
        const int value = g_key_file_get_integer(m_keyFile.get(), "Settings", key, &error);
        if (error) {
            g_error_free(error);
            return std::nullopt;
        }
        return value;
    }
    std::optional<bool> boolean(const char *key) const
    {
        GError *error = nullptr;
        const bool value = g_key_file_get_boolean(m_keyFile.get(), "Settings", key, &error);
        if (error) {
            g_error_free(error);
            return std::nullopt;
        }
        return value;
    }

private:
    std::string m_text;
    std::unique_ptr<GKeyFile, decltype(&g_key_file_free)> m_keyFile{g_key_file_new(), g_key_file_free};
    bool m_parsed = false;
};

static GtkSettings defaultSettings()
{
    GtkSettings settings;
    settings.fontFamily = "Noto Sans";
    settings.fontPointSize = 10.5;
    settings.iconTheme = "Cutefish";
    settings.cursorTheme = "default";
    return settings;
}

TEST(GtkSettingsTest, DecorationLayoutIsNotQuoted)
{
    const GtkSettingsIni ini(defaultSettings());
    ASSERT_TRUE(ini.parsed()) << ini.text();
    // A quoted value makes GTK look for a button named "close and drop it.
    EXPECT_NE(ini.text().find("\ngtk-decoration-layout=close,minimize,maximize:\n"), std::string::npos)
            << ini.text();
    EXPECT_EQ(ini.string("gtk-decoration-layout"), "close,minimize,maximize:");
}

TEST(GtkSettingsTest, GtkReadsEveryValue)
{
    const GtkSettingsIni ini(defaultSettings());
    ASSERT_TRUE(ini.parsed()) << ini.text();
    EXPECT_EQ(ini.string("gtk-font-name"), "Noto Sans 10.5");
    EXPECT_EQ(ini.string("gtk-theme-name"), "Adwaita");
    EXPECT_EQ(ini.string("gtk-icon-theme-name"), "Cutefish");
    EXPECT_EQ(ini.string("gtk-cursor-theme-name"), "default");
    EXPECT_EQ(ini.integer("gtk-cursor-theme-size"), 24);
    EXPECT_EQ(ini.boolean("gtk-application-prefer-dark-theme"), false);
    EXPECT_EQ(ini.boolean("gtk-enable-animations"), true);
    EXPECT_EQ(ini.integer("gtk-xft-antialias"), 1);
    EXPECT_EQ(ini.integer("gtk-xft-hinting"), 1);
    EXPECT_EQ(ini.string("gtk-xft-hintstyle"), "hintfull");
    EXPECT_EQ(ini.string("gtk-xft-rgba"), "rgb");
}

TEST(GtkSettingsTest, TextReachesGtkUnchanged)
{
    // What base::Settings would have quoted or escaped in the QSettings way.
    GtkSettings settings = defaultSettings();
    settings.fontFamily = "@Foo, \"Bar\"; Sans=1";
    settings.iconTheme = "  Icons\\Dark ";
    settings.cursorTheme = "Breeze,Snow";
    settings.darkMode = true;
    settings.fontAntialias = false;
    settings.fontHintStyle = "hintnone";

    const GtkSettingsIni ini(settings);
    ASSERT_TRUE(ini.parsed()) << ini.text();
    EXPECT_EQ(ini.string("gtk-font-name"), "@Foo, \"Bar\"; Sans=1 10.5");
    EXPECT_EQ(ini.string("gtk-icon-theme-name"), "  Icons\\Dark ");
    EXPECT_EQ(ini.string("gtk-cursor-theme-name"), "Breeze,Snow");
    EXPECT_EQ(ini.string("gtk-theme-name"), "Adwaita-dark");
    EXPECT_EQ(ini.boolean("gtk-application-prefer-dark-theme"), true);
    EXPECT_EQ(ini.integer("gtk-xft-antialias"), 0);
    EXPECT_EQ(ini.integer("gtk-xft-hinting"), 0);
    EXPECT_EQ(ini.string("gtk-xft-rgba"), "none");
}
