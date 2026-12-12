#include "i18n.h"
#include "config.h"

#include <QCoreApplication>
#include <QLocale>
#include <QMap>
#include <QVariant>

AppI18n::AppI18n(QObject *parent)
    : QObject(parent)
{
}

AppI18n &AppI18n::instance()
{
    static AppI18n inst;
    return inst;
}

AppI18n::AppLang AppI18n::resolveLanguage(const QString &langCode)
{
    const QString code = langCode.trimmed();
    if (code.isEmpty()
        || code.compare(QStringLiteral("id_ID"), Qt::CaseInsensitive) == 0
        || code.startsWith(QStringLiteral("id"), Qt::CaseInsensitive)) {
        return LangIndonesian;
    }
    if (code.compare(QStringLiteral("Auto"), Qt::CaseInsensitive) == 0) {
        const QLocale sys = QLocale::system();
        if (sys.language() == QLocale::Indonesian
            || sys.name().startsWith(QStringLiteral("id"), Qt::CaseInsensitive)) {
            return LangIndonesian;
        }
        return LangEnglish;
    }
    return LangEnglish;
}

void AppI18n::applyLanguage(const QString &langCode, bool persistToConfig)
{
    QString normCode;
    const QString trimmed = langCode.trimmed();
    if (trimmed.compare(QStringLiteral("Auto"), Qt::CaseInsensitive) == 0) {
        normCode = QStringLiteral("Auto");
    } else if (resolveLanguage(trimmed) == LangIndonesian) {
        normCode = QStringLiteral("id_ID");
    } else {
        normCode = QStringLiteral("en_US");
    }

    const AppLang nextLang = resolveLanguage(normCode);
    const bool changed = (!m_initialized || normCode != m_configuredCode || nextLang != m_effectiveLang);

    m_configuredCode = normCode;
    m_effectiveLang = nextLang;
    m_initialized = true;

    if (persistToConfig) {
        QMap<QString, QVariant> values;
        values.insert(QStringLiteral("Language"), normCode);
        Config::getInstance().updateCommonConfig(values);
    }

    if (QCoreApplication *app = QCoreApplication::instance()) {
        if (m_translatorInstalled) {
            app->removeTranslator(&m_qtTranslator);
            m_translatorInstalled = false;
        }
        if (m_qtTranslator.load(QStringLiteral(":/i18n/en_US.qm"))) {
            app->installTranslator(&m_qtTranslator);
            m_translatorInstalled = true;
        }
    }

    if (changed) {
        emit languageChanged();
    }
}
