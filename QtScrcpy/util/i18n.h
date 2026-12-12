#ifndef I18N_H
#define I18N_H

#include <QObject>
#include <QString>
#include <QTranslator>

class AppI18n : public QObject
{
    Q_OBJECT
public:
    enum AppLang {
        LangIndonesian = 0,
        LangEnglish = 1
    };

    static AppI18n &instance();

    QString configuredLanguageCode() const { return m_configuredCode; }
    AppLang effectiveLanguage() const { return m_effectiveLang; }
    bool isIndonesian() const { return m_effectiveLang == LangIndonesian; }

    static AppLang resolveLanguage(const QString &langCode);
    void applyLanguage(const QString &langCode, bool persistToConfig = true);

signals:
    void languageChanged();

private:
    explicit AppI18n(QObject *parent = nullptr);

    QString m_configuredCode = QStringLiteral("id_ID");
    AppLang m_effectiveLang = LangIndonesian;
    QTranslator m_qtTranslator;
    bool m_translatorInstalled = false;
    bool m_initialized = false;
};

inline QString trPlus(const QString &idText, const QString &enText)
{
    return AppI18n::instance().isIndonesian() ? idText : enText;
}

#endif // I18N_H
