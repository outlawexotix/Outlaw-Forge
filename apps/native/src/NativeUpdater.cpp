#include "NativeUpdater.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QVersionNumber>

namespace {
const QString releasePath = QStringLiteral("/outlawexotix/Outlaw-Forge/releases/download/");

QNetworkRequest requestFor(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "Outlaw-Forge-Native");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(30000);
    return request;
}
}

NativeUpdaterSupport::Selection NativeUpdaterSupport::selectUpdate(const QJsonArray &releases,
                                                                    const QString &installedVersion)
{
    static const QRegularExpression tagPattern(QStringLiteral(R"(^native-v(\d+\.\d+\.\d+)$)"));
    QJsonObject newestRelease;
    QString newestVersion;
    for (const auto &entry : releases) {
        const auto candidate = entry.toObject();
        if (candidate.value("draft").toBool() || candidate.value("prerelease").toBool())
            continue;
        const auto match = tagPattern.match(candidate.value("tag_name").toString());
        if (match.hasMatch() && QVersionNumber::fromString(match.captured(1))
                > QVersionNumber::fromString(newestVersion)) {
            newestRelease = candidate;
            newestVersion = match.captured(1);
        }
    }

    Selection selection;
    if (newestVersion.isEmpty())
        return selection;

    selection.version = newestVersion;
    if (QVersionNumber::fromString(newestVersion) <= QVersionNumber::fromString(installedVersion)) {
        selection.status = SelectionStatus::UpToDate;
        return selection;
    }

    const QString tag = newestRelease.value("tag_name").toString();
    const QString filename = QStringLiteral("OutlawForgeNative-%1-win-x64-Setup.exe").arg(newestVersion);
    static const QRegularExpression digestPattern(QStringLiteral("^sha256:([0-9a-fA-F]{64})$"));
    const QUrl expectedUrl(QStringLiteral("https://github.com") + releasePath + tag + '/' + filename);
    for (const auto &entry : newestRelease.value("assets").toArray()) {
        const auto asset = entry.toObject();
        const QString digest = asset.value("digest").toString();
        const auto digestMatch = digestPattern.match(digest);
        const qint64 size = asset.value("size").toInteger();
        const QUrl url(asset.value("browser_download_url").toString());
        if (asset.value("name").toString() != filename || !digestMatch.hasMatch()
            || size <= 0 || size > maximumInstallerSize || url != expectedUrl)
            continue;
        selection.status = SelectionStatus::UpdateAvailable;
        selection.filename = filename;
        selection.url = url;
        selection.digest = QByteArray::fromHex(digestMatch.captured(1).toLatin1());
        selection.size = size;
        return selection;
    }

    selection.status = SelectionStatus::InvalidInstaller;
    return selection;
}

bool NativeUpdater::supported() const
{
#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
    return true;
#else
    return false;
#endif
}

void NativeUpdater::finish(const QString &message)
{
    m_busy = false;
    m_message = message;
    emit changed();
}

void NativeUpdater::check()
{
    if (!supported() || m_busy)
        return;
    m_url = QUrl();
    m_busy = true;
    m_message = tr("Checking for updates to version %1...").arg(QCoreApplication::applicationVersion());
    emit changed();

    auto *reply = m_network.get(requestFor(QUrl(QStringLiteral(
        "https://api.github.com/repos/outlawexotix/Outlaw-Forge/releases?per_page=30"))));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 404) {
            finish(tr("No public release is available to check."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            finish(tr("Could not check for updates. %1").arg(reply->errorString()));
            return;
        }

        const auto listing = QJsonDocument::fromJson(reply->readAll());
        if (!listing.isArray()) {
            finish(tr("GitHub returned an invalid release listing."));
            return;
        }
        const auto selection = NativeUpdaterSupport::selectUpdate(listing.array(), QCoreApplication::applicationVersion());
        if (selection.status == NativeUpdaterSupport::SelectionStatus::NoNativeRelease) {
            finish(tr("No public native release is available yet."));
            return;
        }
        const QString installed = QCoreApplication::applicationVersion();
        if (selection.status == NativeUpdaterSupport::SelectionStatus::UpToDate) {
            finish(tr("Version %1 is up to date.").arg(installed));
            return;
        }
        if (selection.status == NativeUpdaterSupport::SelectionStatus::UpdateAvailable) {
            m_url = selection.url;
            m_digest = selection.digest;
            m_filename = selection.filename;
            m_size = selection.size;
            finish(tr("Version %1 is available. You have version %2.").arg(selection.version, installed));
            return;
        }
        finish(tr("Version %1 has no Windows installer with a SHA-256 checksum.").arg(selection.version));
    });
}

void NativeUpdater::install()
{
    if (!available() || m_busy)
        return;
    m_busy = true;
    m_message = tr("Downloading the Windows installer...");
    emit changed();

    auto *reply = m_network.get(requestFor(m_url));
    connect(reply, &QNetworkReply::downloadProgress, this, [this, reply](qint64 received, qint64) {
        if (received > m_size)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            finish(tr("Could not download the installer. %1").arg(reply->errorString()));
            return;
        }
        const QByteArray data = reply->readAll();
        if (data.size() != m_size || QCryptographicHash::hash(data, QCryptographicHash::Sha256) != m_digest) {
            finish(tr("The installer failed its integrity check."));
            return;
        }
        QTemporaryDir directory(QDir::temp().filePath(QStringLiteral("OutlawForgeUpdate-XXXXXX")));
        const QString path = directory.filePath(m_filename);
        QSaveFile file(path);
        if (!directory.isValid() || !file.open(QIODevice::WriteOnly) || file.write(data) != data.size()
            || !file.commit() || !QProcess::startDetached(path, {})) {
            finish(tr("Could not start the Windows installer."));
            return;
        }
        directory.setAutoRemove(false);
        finish(tr("The installer has opened."));
        emit installerStarted();
    });
}
