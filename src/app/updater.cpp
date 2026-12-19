// RB-Files: finding and installing new versions. (MIT)
#include "updater.h"
#include "sha256.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

namespace rbfiles {

static const char *kFeed = "https://api.github.com/repos/Edx-X11/RB-Files/releases/latest";

static InstallKind detectKind()
{
    const QString dir = QCoreApplication::applicationDirPath();
#if defined(Q_OS_WIN)
    return QFileInfo::exists(dir + QStringLiteral("/unins000.exe")) ? InstallKind::WindowsInstaller : InstallKind::WindowsPortable;
#elif defined(Q_OS_MACOS)
    return dir.endsWith(QLatin1String(".app/Contents/MacOS")) ? InstallKind::MacApp : InstallKind::Source;
#else
#ifdef RBFILES_PACKAGED
    return InstallKind::PackageManager;
#else
    return QCoreApplication::applicationFilePath().startsWith(QLatin1String("/usr/")) ? InstallKind::PackageManager : InstallKind::Source;
#endif
#endif
}

Updater &Updater::instance()
{
    static Updater u;
    return u;
}

Updater::Updater()
    : m_settings(QStringLiteral("RBIndustries"), QStringLiteral("RB-Files")), m_kind(detectKind()),
      m_feed(qEnvironmentVariable("RBFILES_UPDATE_FEED", QString::fromLatin1(kFeed)))
{
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { onQuit(); });
}

QString Updater::kindText() const
{
    switch (m_kind) {
    case InstallKind::WindowsInstaller:
        return tr("New versions download in the background and install when you close RB-Files.");
    case InstallKind::MacApp:
        return canInstall() ? tr("New versions download in the background and install when you close RB-Files.")
                            : tr("RB-Files can't replace itself where it is; new versions open as a disk image.");
    case InstallKind::PackageManager:
#ifdef RBFILES_PACKAGED
        return tr("%1 keeps RB-Files up to date.").arg(QStringLiteral(RBFILES_PACKAGED));
#else
        return tr("Your package manager keeps RB-Files up to date.");
#endif
    default:
        return tr("This copy doesn't update itself; new versions are on the releases page.");
    }
}

bool Updater::canInstall() const
{
    if (m_kind == InstallKind::WindowsInstaller) return true;
    if (m_kind == InstallKind::MacApp) {
        QDir bundle(QCoreApplication::applicationDirPath());   // …/RB-Files.app/Contents/MacOS
        bundle.cdUp();
        bundle.cdUp();
        return QFileInfo(QFileInfo(bundle.absolutePath()).absolutePath()).isWritable();
    }
    return false;
}

bool Updater::autoCheck() const
{
    return m_settings.value(QStringLiteral("updates/check"), true).toBool();
}

void Updater::setAutoCheck(bool on)
{
    m_settings.setValue(QStringLiteral("updates/check"), on);
    emit changed();
}

bool Updater::installOnQuit() const
{
    return m_settings.value(QStringLiteral("updates/install"), true).toBool();
}

void Updater::setInstallOnQuit(bool on)
{
    m_settings.setValue(QStringLiteral("updates/install"), on);
    if (on && m_state == State::Available && canInstall()) download();
    emit changed();
}

void Updater::setState(State s, const QString &error)
{
    m_state = s;
    m_error = error;
    emit changed();
}

void Updater::checkIfDue()
{
    // releases are numbered 0.1.N; a copy built from the source is just "0.1", and doesn't check on its own
    if (!autoCheck() || versionNumbers(QCoreApplication::applicationVersion().toStdString()).size() < 3) return;
    const QDateTime last = m_settings.value(QStringLiteral("updates/lastCheck")).toDateTime();
    if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 20 * 3600) {
        // checked today: but a download found then may still be waiting
        const QString version = m_settings.value(QStringLiteral("updates/lastSeen")).toString();
        if (version.isEmpty() || compareVersions(version.toStdString(), QCoreApplication::applicationVersion().toStdString()) <= 0) return;
    }
    check(false);
}

static QNetworkRequest request(const QString &url)
{
    QNetworkRequest r{QUrl(url)};
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("RB-Files/%1 (+https://files.etworks.xyz/)").arg(QCoreApplication::applicationVersion()));
    r.setRawHeader("Accept", "application/vnd.github+json");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setTransferTimeout(60000);
    return r;
}

void Updater::check(bool manual)
{
    if (m_state == State::Checking || m_state == State::Downloading) return;
    m_manual = manual;
    setState(State::Checking);
    QNetworkReply *reply = m_net.get(request(m_feed));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setState(State::Failed, tr("Couldn't reach GitHub: %1").arg(reply->errorString()));
            return;
        }
        const QJsonObject rel = QJsonDocument::fromJson(reply->readAll()).object();
        Release r;
        r.version = rel.value(QStringLiteral("tag_name")).toString();
        if (r.version.startsWith(QLatin1Char('v'))) r.version.remove(0, 1);
        r.url = rel.value(QStringLiteral("html_url")).toString(QStringLiteral("https://github.com/Edx-X11/RB-Files/releases"));
        r.notes = rel.value(QStringLiteral("body")).toString().left(4000);
        r.assetName = QString::fromStdString(updateAsset(m_kind, r.version.toStdString()));
        for (const QJsonValue &a : rel.value(QStringLiteral("assets")).toArray()) {
            const QString name = a.toObject().value(QStringLiteral("name")).toString();
            const QString url = a.toObject().value(QStringLiteral("browser_download_url")).toString();
            if (!r.assetName.isEmpty() && name == r.assetName) r.assetUrl = url;
            if (name == QLatin1String("SHA256SUMS")) r.sumsUrl = url;
        }
        if (versionNumbers(r.version.toStdString()).empty()) {
            setState(State::Failed, tr("GitHub's newest release has no version number."));
            return;
        }
        m_settings.setValue(QStringLiteral("updates/lastCheck"), QDateTime::currentDateTimeUtc());
        m_settings.setValue(QStringLiteral("updates/lastSeen"), r.version);
        m_release = r;
        if (compareVersions(r.version.toStdString(), QCoreApplication::applicationVersion().toStdString()) <= 0) {
            setState(State::UpToDate);
            return;
        }
        setState(State::Available);
        if (canInstall() && (installOnQuit() || m_manual) && !r.assetUrl.isEmpty() && !r.sumsUrl.isEmpty()) download();
    });
}

void Updater::download()
{
    const Release r = m_release;
    if (r.assetUrl.isEmpty() || r.sumsUrl.isEmpty()) {
        setState(State::Failed, tr("The release has no %1 or no SHA256SUMS.").arg(r.assetName));
        return;
    }
    setState(State::Downloading);
    QNetworkReply *sums = m_net.get(request(r.sumsUrl));
    connect(sums, &QNetworkReply::finished, this, [this, sums, r] {
        sums->deleteLater();
        const std::string want = checksumFor(sums->readAll().toStdString(), r.assetName.toStdString());
        if (sums->error() != QNetworkReply::NoError || want.empty()) {
            setState(State::Failed, tr("Couldn't read the release's checksums, so nothing was installed."));
            return;
        }
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/updates");
        QDir().mkpath(dir);
        const QString path = dir + QLatin1Char('/') + r.assetName;
        // downloaded already (a check earlier today): use it if it's the right file
        if (QFile f(path); f.open(QIODevice::ReadOnly)) {
            Sha256 h;
            while (!f.atEnd()) {
                const QByteArray b = f.read(1 << 20);
                h.update(b.constData(), size_t(b.size()));
            }
            if (h.finishHex() == want) {
                m_ready = path;
                setState(State::Ready);
                return;
            }
        }
        auto *out = new QSaveFile(path, this);
        auto *hash = new Sha256();
        if (!out->open(QIODevice::WriteOnly)) {
            delete hash;
            out->deleteLater();
            setState(State::Failed, tr("Couldn't save the download in %1.").arg(QDir::toNativeSeparators(dir)));
            return;
        }
        QNetworkReply *file = m_net.get(request(r.assetUrl));
        connect(file, &QNetworkReply::readyRead, this, [file, out, hash] {
            const QByteArray b = file->readAll();
            hash->update(b.constData(), size_t(b.size()));
            out->write(b);
        });
        connect(file, &QNetworkReply::finished, this, [this, file, out, hash, want, path] {
            file->deleteLater();
            const QByteArray rest = file->readAll();
            hash->update(rest.constData(), size_t(rest.size()));
            out->write(rest);
            const std::string got = hash->finishHex();
            delete hash;
            const bool ok = file->error() == QNetworkReply::NoError && got == want;
            if (ok) out->commit();
            else out->cancelWriting();
            out->deleteLater();
            if (file->error() != QNetworkReply::NoError) {
                setState(State::Failed, tr("The download stopped: %1").arg(file->errorString()));
            } else if (!ok) {
                setState(State::Failed, tr("The download didn't match its SHA-256 checksum, so it wasn't installed."));
            } else {
                m_ready = path;
                setState(State::Ready);
            }
        });
    });
}

bool Updater::install(bool restart)
{
    if (m_state != State::Ready || m_ready.isEmpty() || m_installing) return false;
    const QString tmp = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
#if defined(Q_OS_WIN)
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString local = QDir::fromNativeSeparators(qEnvironmentVariable("LOCALAPPDATA"));
    const QString scope = !local.isEmpty() && appDir.startsWith(local, Qt::CaseInsensitive) ? QStringLiteral("/CURRENTUSER") : QStringLiteral("/ALLUSERS");
    const QStringList args{QStringLiteral("/SP-"), QStringLiteral("/VERYSILENT"), QStringLiteral("/SUPPRESSMSGBOXES"), QStringLiteral("/NORESTART"),
                           QStringLiteral("/NOCANCEL"), QStringLiteral("/CLOSEAPPLICATIONS"), scope};
    bool ok;
    if (restart) {
        // a little script: wait for RB-Files to close, run the setup, open the new RB-Files
        const QString script = tmp + QStringLiteral("/rb-files-update.cmd");
        QFile f(script);
        ok = f.open(QIODevice::WriteOnly | QIODevice::Truncate);
        if (ok) {
            f.write(QStringLiteral("@echo off\r\nping -n 3 127.0.0.1 >nul\r\n\"%1\" %2\r\nstart \"\" \"%3\"\r\n")
                        .arg(QDir::toNativeSeparators(m_ready), args.join(QLatin1Char(' ')),
                             QDir::toNativeSeparators(QCoreApplication::applicationFilePath()))
                        .toLocal8Bit());
            f.close();
            QProcess p;
            p.setProgram(QStringLiteral("cmd.exe"));
            p.setArguments({QStringLiteral("/c"), QDir::toNativeSeparators(script)});
            p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= 0x08000000; });   // CREATE_NO_WINDOW
            ok = p.startDetached();
        }
    } else {
        ok = QProcess::startDetached(m_ready, args);
    }
#elif defined(Q_OS_MACOS)
    if (!canInstall()) return false;
    QDir bundle(QCoreApplication::applicationDirPath());
    bundle.cdUp();
    bundle.cdUp();
    const QString app = bundle.absolutePath();
    if (!app.endsWith(QLatin1String(".app"))) return false;
    // after RB-Files has closed: mount the disk image, copy the new app next to the old one, swap them, open it
    const QString script = tmp + QStringLiteral("/rb-files-update.sh");
    QFile f(script);
    bool ok = f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    if (ok) {
        auto q = [](QString s) { return QLatin1Char('\'') + s.replace(QLatin1Char('\''), QStringLiteral("'\\''")) + QLatin1Char('\''); };
        f.write(QStringLiteral("#!/bin/sh\n"
                               "while kill -0 %1 2>/dev/null; do sleep 0.5; done\n"
                               "mnt=$(mktemp -d) || exit 1\n"
                               "hdiutil attach -nobrowse -readonly -noautoopen -mountpoint \"$mnt\" %2 >/dev/null || exit 1\n"
                               "app=%3\n"
                               "ditto \"$mnt/RB-Files.app\" \"$app.new\" && mv \"$app\" \"$app.old\" && mv \"$app.new\" \"$app\" && rm -rf \"$app.old\"\n"
                               "hdiutil detach \"$mnt\" >/dev/null\n"
                               "%4\n")
                    .arg(QCoreApplication::applicationPid())
                    .arg(q(m_ready), q(app), restart ? QStringLiteral("open \"$app\"") : QString())
                    .toUtf8());
        f.close();
        ok = QProcess::startDetached(QStringLiteral("/bin/sh"), {script});
    }
#else
    Q_UNUSED(restart);
    Q_UNUSED(tmp);
    bool ok = false;
#endif
    if (!ok) {
        setState(State::Failed, tr("Couldn't start the installer."));
        return false;
    }
    m_installing = true;
    QCoreApplication::quit();
    return true;
}

void Updater::onQuit()
{
    if (!m_hold && !m_installing && m_state == State::Ready && installOnQuit()) install(false);
}

} // namespace rbfiles
