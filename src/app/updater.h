// RB-Files: finding and installing new versions.
//
// Once a day RB-Files asks GitHub for its newest release. A Windows install (from the setup) and the Mac app can
// update themselves: the new setup or disk image is downloaded in the background, checked against the release's
// SHA256SUMS, and installed when RB-Files closes (or straight away, with a restart, if you say so). A copy installed
// by a package manager leaves updates to it, and a copy you unzipped or built gets a link to the download. (MIT)
#pragma once

#include "update.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QSettings>

namespace rbfiles {

class Updater : public QObject {
    Q_OBJECT
public:
    static Updater &instance();

    struct Release {
        QString version, url, notes, assetUrl, sumsUrl, assetName;
    };
    enum class State { Idle, Checking, UpToDate, Available, Downloading, Ready, Failed };

    InstallKind kind() const { return m_kind; }
    QString kindText() const;              // how this copy updates, in a sentence
    bool canInstall() const;               // the setup or the Mac app, where there's somewhere to write
    State state() const { return m_state; }
    const Release &release() const { return m_release; }
    QString error() const { return m_error; }
    QString readyFile() const { return m_ready; }

    bool autoCheck() const;
    void setAutoCheck(bool on);
    bool installOnQuit() const;            // download in the background and install when RB-Files closes
    void setInstallOnQuit(bool on);

    void setFeed(const QString &url) { m_feed = url; }   // for tests: a release.json, even a file:// one
    void holdInstall() { m_hold = true; }                // don't install on the way out (rb-files --check-updates)
    void checkIfDue();                     // at start-up: once a day, if checks are on
    void check(bool manual);
    void download();                       // the new setup or disk image, checked against SHA256SUMS
    // Runs the new version's installer. With restart, RB-Files opens again afterwards; it quits either way.
    bool install(bool restart);

signals:
    void changed();

private:
    Updater();
    void setState(State s, const QString &error = {});
    void onQuit();

    QSettings m_settings;
    QNetworkAccessManager m_net;
    InstallKind m_kind;
    QString m_feed;
    State m_state = State::Idle;
    Release m_release;
    QString m_error, m_ready;
    bool m_manual = false;
    bool m_installing = false;
    bool m_hold = false;
};

} // namespace rbfiles
