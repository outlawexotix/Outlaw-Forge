#include "../src/NativeUpdater.h"

#include <QJsonObject>
#include <QtTest>

namespace {
using NativeUpdaterSupport::SelectionStatus;

QJsonObject installerAsset(const QString &version,
                           const QString &name = {},
                           const QString &url = {},
                           const QString &digest = {},
                           qint64 size = 1024)
{
    const QString tag = QStringLiteral("native-v%1").arg(version);
    const QString filename = QStringLiteral("OutlawForgeNative-%1-win-x64-Setup.exe").arg(version);
    return {
        {QStringLiteral("name"), name.isEmpty() ? filename : name},
        {QStringLiteral("browser_download_url"), url.isEmpty()
             ? QStringLiteral("https://github.com/outlawexotix/Outlaw-Forge/releases/download/%1/%2").arg(tag, filename)
             : url},
        {QStringLiteral("digest"), digest.isEmpty()
             ? QStringLiteral("sha256:") + QString(64, QLatin1Char('a'))
             : digest},
        {QStringLiteral("size"), size}
    };
}

QJsonObject nativeRelease(const QString &version,
                          const QJsonArray &assets = {},
                          bool draft = false,
                          bool prerelease = false)
{
    return {
        {QStringLiteral("tag_name"), QStringLiteral("native-v%1").arg(version)},
        {QStringLiteral("draft"), draft},
        {QStringLiteral("prerelease"), prerelease},
        {QStringLiteral("assets"), assets}
    };
}

NativeUpdaterSupport::Selection select(const QString &version,
                                       const QJsonObject &asset = {})
{
    const QJsonObject selectedAsset = asset.isEmpty() ? installerAsset(version) : asset;
    return NativeUpdaterSupport::selectUpdate({nativeRelease(version, {selectedAsset})}, QStringLiteral("0.1.0"));
}
}

class NativeUpdaterTests : public QObject
{
    Q_OBJECT

private slots:
    void choosesHighestStableNativeVersion()
    {
        const QJsonArray releases{
            nativeRelease(QStringLiteral("0.9.0"), {installerAsset(QStringLiteral("0.9.0"))}),
            nativeRelease(QStringLiteral("0.10.0"), {installerAsset(QStringLiteral("0.10.0"))}),
            nativeRelease(QStringLiteral("9.0.0"), {installerAsset(QStringLiteral("9.0.0"))}, true),
            nativeRelease(QStringLiteral("8.0.0"), {installerAsset(QStringLiteral("8.0.0"))}, false, true),
            QJsonObject{{QStringLiteral("tag_name"), QStringLiteral("v99.0.0")},
                        {QStringLiteral("assets"), QJsonArray{installerAsset(QStringLiteral("99.0.0"))}}}
        };

        const auto result = NativeUpdaterSupport::selectUpdate(releases, QStringLiteral("0.1.0"));
        QVERIFY(result.status == SelectionStatus::UpdateAvailable);
        QCOMPARE(result.version, QStringLiteral("0.10.0"));
    }

    void acceptsOnlyExactInstallerNameAndDownloadUrl()
    {
        const QString version = QStringLiteral("1.2.3");
        const auto valid = select(version);
        QVERIFY(valid.status == SelectionStatus::UpdateAvailable);
        QCOMPARE(valid.filename, QStringLiteral("OutlawForgeNative-1.2.3-win-x64-Setup.exe"));
        QCOMPARE(valid.url, QUrl(QStringLiteral("https://github.com/outlawexotix/Outlaw-Forge/releases/download/native-v1.2.3/OutlawForgeNative-1.2.3-win-x64-Setup.exe")));

        const auto wrongName = select(version, installerAsset(version, QStringLiteral("other.exe")));
        QVERIFY(wrongName.status == SelectionStatus::InvalidInstaller);

        const auto wrongUrl = select(version, installerAsset(version, {}, QStringLiteral("https://attacker.example/setup.exe")));
        QVERIFY(wrongUrl.status == SelectionStatus::InvalidInstaller);
    }

    void rejectsBadOrMissingDigest()
    {
        const QString version = QStringLiteral("1.2.3");
        const auto badDigest = select(version, installerAsset(version, {}, {}, QStringLiteral("sha256:xyz")));
        QVERIFY(badDigest.status == SelectionStatus::InvalidInstaller);

        auto missingDigest = installerAsset(version);
        missingDigest.remove(QStringLiteral("digest"));
        QVERIFY(select(version, missingDigest).status == SelectionStatus::InvalidInstaller);
    }

    void enforcesInstallerSizeLimits()
    {
        const QString version = QStringLiteral("1.2.3");
        for (const qint64 size : {qint64(0), qint64(-1), NativeUpdaterSupport::maximumInstallerSize + 1})
            QVERIFY(select(version, installerAsset(version, {}, {}, {}, size)).status == SelectionStatus::InvalidInstaller);

        const auto atLimit = select(version, installerAsset(version, {}, {}, {}, NativeUpdaterSupport::maximumInstallerSize));
        QVERIFY(atLimit.status == SelectionStatus::UpdateAvailable);
        QCOMPARE(atLimit.size, NativeUpdaterSupport::maximumInstallerSize);
    }

    void treatsInstalledVersionAtOrAboveReleaseAsCurrent()
    {
        const QJsonArray releases{
            nativeRelease(QStringLiteral("1.2.3")),
            nativeRelease(QStringLiteral("1.2.2"), {installerAsset(QStringLiteral("1.2.2"))})
        };
        QVERIFY(NativeUpdaterSupport::selectUpdate(releases, QStringLiteral("1.2.3")).status
                == SelectionStatus::UpToDate);
        QVERIFY(NativeUpdaterSupport::selectUpdate(releases, QStringLiteral("1.3.0")).status
                == SelectionStatus::UpToDate);
    }

    void reportsWhenNoStableNativeReleaseExists()
    {
        const QJsonArray releases{
            nativeRelease(QStringLiteral("1.2.3"), {}, true),
            nativeRelease(QStringLiteral("1.2.2"), {}, false, true),
            QJsonObject{{QStringLiteral("tag_name"), QStringLiteral("v8.0.0")}}
        };
        QVERIFY(NativeUpdaterSupport::selectUpdate(releases, QStringLiteral("0.1.0")).status
                == SelectionStatus::NoNativeRelease);
    }
};

QTEST_GUILESS_MAIN(NativeUpdaterTests)
#include "NativeUpdaterTests.moc"
