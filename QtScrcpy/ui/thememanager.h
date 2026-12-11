#ifndef THEMEMANAGER_H
#define THEMEMANAGER_H

#include <QString>
#include <QStringList>

class ThemeManager
{
public:
    enum ThemeId {
        QtScrcpyPlusSignature = 0,
        MidnightNeon = 1,
        ObsidianEmerald = 2,
        CrimsonCarbon = 3,
        NordFrost = 4,
        MacLightClean = 5
    };

    static QStringList themeNames();
    static int savedThemeIndex();
    static void saveThemeIndex(int index);
    static void applyTheme(int index);
};

#endif // THEMEMANAGER_H
