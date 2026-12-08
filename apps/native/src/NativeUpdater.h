#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

class NativeUpdater : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)

public:
    bool supported() const;
    bool busy() const { return m_busy; }
    bool available() const { return m_url.isValid(); }
    QString message() const { return m_message; }

    Q_INVOKABLE void check();
    Q_INVOKABLE void install();

signals:
    void changed();
    void installerStarted();

private:
    void finish(const QString &message);
    QNetworkAccessManager m_network;
    QUrl m_url;
    QByteArray m_digest;
    QString m_filename;
    QString m_message;
    qint64 m_size = 0;
    bool m_busy = false;
};
