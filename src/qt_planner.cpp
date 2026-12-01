// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "qt_planner.h"

#include <QDesktopServices>
#include <QElapsedTimer>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include "simbrief.h"
#include "url.h"

namespace {

constexpr int kRunwayTimeoutMs = 8'000;  // D-105
constexpr int kOfpTimeoutMs = 15'000;

QNetworkRequest request(const std::string& url, int timeoutMs) {
    QNetworkRequest r(QUrl(QString::fromStdString(url)));
    r.setTransferTimeout(timeoutMs);
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("BlockTime/" BLOCKTIME_VERSION " (open source)"));
    return r;
}

}  // namespace

QtPlanner::QtPlanner(blocktime::AppSettings settings, QObject* parent)
    : QObject(parent), settings_(std::move(settings)) {}

void QtPlanner::fetchRunways(QString origin, QString destination,
                             std::function<void(blocktime::AtisRunways, QString)> done) {
    if (settings_.sayIntentionsApiKey.empty() || settings_.sayIntentionsDeveloperKey.empty()) {
        done({}, QStringLiteral("No SayIntentions keys in settings.json"));
        return;
    }
    QNetworkRequest r = request(
        blocktime::getWxUrl(settings_.sayIntentionsApiKey, origin.toStdString(), destination.toStdString()),
        kRunwayTimeoutMs);
    r.setRawHeader("X-Developer-Key", QByteArray::fromStdString(settings_.sayIntentionsDeveloperKey));
    QNetworkReply* reply = network_.get(r);
    connect(reply, &QNetworkReply::finished, this, [reply, origin, destination, done = std::move(done)] {
        reply->deleteLater();
        const QByteArray body = reply->readAll();
        // The error text can quote the URL, which holds the pilot key: say only that it failed.
        if (body.isEmpty() && reply->error() != QNetworkReply::NoError) {
            done({}, QStringLiteral("SayIntentions didn't answer"));
            return;
        }
        // A wrong key or a server error must not look like an airport without an ATIS (D-105). SayIntentions' error
        // text quotes no key.
        if (const std::string error = blocktime::atisError(body.toStdString()); !error.empty()) {
            done({}, "SayIntentions: " + QString::fromStdString(error));
            return;
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 400) {
            done({}, QStringLiteral("SayIntentions answered HTTP %1").arg(status));
            return;
        }
        done(blocktime::parseAtisRunways(body.toStdString(), origin.toStdString(), destination.toStdString()), {});
    });
}

void QtPlanner::fetchLatestOfp(std::function<void(QByteArray, QString)> done) {
    if (settings_.simbriefUserId.empty()) {
        done({}, QStringLiteral("Add simbrief_user_id to settings.json"));
        return;
    }
    QNetworkReply* reply = network_.get(request(blocktime::ofpFetchUrl(settings_.simbriefUserId), kOfpTimeoutMs));
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        const QByteArray body = reply->readAll();
        if (body.isEmpty() && reply->error() != QNetworkReply::NoError) {
            done({}, QStringLiteral("Couldn't reach SimBrief: ") + reply->errorString());
            return;
        }
        done(body, {});
    });
}

void QtPlanner::openUrl(const QString& url) { QDesktopServices::openUrl(QUrl(url)); }

void QtPlanner::fetchWx(QString icao, std::function<void(QByteArray, QString)> done) {
    getSayIntentions(blocktime::getWxUrl(settings_.sayIntentionsApiKey, icao.toStdString()), std::move(done));
}

void QtPlanner::fetchCommsHistory(std::function<void(QByteArray, QString)> done) {
    getSayIntentions(blocktime::commsHistoryUrl(settings_.sayIntentionsApiKey), std::move(done));
}

void QtPlanner::fetchSiFlight(std::function<void(QByteArray, QString)> done) {
    // The SayIntentions client on this PC; it answers only while it runs. The body holds the pilot's key: it's
    // parsed for a few fields and never logged.
    QNetworkReply* reply = network_.get(request(blocktime::kSiFlightJsonUrl, kRunwayTimeoutMs));
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            done({}, QStringLiteral("SayIntentions isn't running"));
            return;
        }
        done(reply->readAll(), {});
    });
}

void QtPlanner::assignGate(QString gate, QString icao, std::function<void(QByteArray, QString)> done) {
    getSayIntentions(blocktime::assignGateUrl(settings_.sayIntentionsApiKey, gate.toStdString(), icao.toStdString()),
                     std::move(done));
}

void QtPlanner::fetchParking(std::function<void(QByteArray, QString)> done) {
    getSayIntentions(blocktime::getParkingUrl(settings_.sayIntentionsApiKey), std::move(done));
}

void QtPlanner::setVar(QString var, QString value, QString category,
                       std::function<void(blocktime::SiCallResult)> done) {
    const std::string apiKey = settings_.sayIntentionsApiKey, developerKey = settings_.sayIntentionsDeveloperKey;
    if (apiKey.empty() || developerKey.empty()) {
        done({0, "", "No SayIntentions keys in settings.json", 0});
        return;
    }
    QNetworkRequest r = request(
        blocktime::setVarUrl(apiKey, var.toStdString(), value.toStdString(), category.toStdString()), kRunwayTimeoutMs);
    r.setRawHeader("X-Developer-Key", QByteArray::fromStdString(developerKey));
    QElapsedTimer timer;
    timer.start();
    QNetworkReply* reply = network_.get(r);
    connect(reply, &QNetworkReply::finished, this, [reply, timer, apiKey, developerKey, done = std::move(done)] {
        reply->deleteLater();
        blocktime::SiCallResult result;
        result.elapsedMs = timer.elapsed();
        result.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // Everything here is logged: mask both keys (and the key as the URL spells it) in case an answer or Qt's
        // error text quotes the URL.
        const std::vector<std::string> keys{apiKey, blocktime::percentEncode(apiKey), developerKey};
        result.body = blocktime::redactKeys(reply->readAll().toStdString(), keys);
        // An HTTP error speaks for itself through the status and body; this is for no answer at all.
        if (result.httpStatus == 0 && reply->error() != QNetworkReply::NoError) {
            result.error = blocktime::redactKeys(
                "network: " + reply->errorString().toStdString() + " (QNetworkReply::NetworkError " +
                    std::to_string(static_cast<int>(reply->error())) + ")",
                keys);
        }
        done(std::move(result));
    });
}

void QtPlanner::getSayIntentions(const std::string& url, std::function<void(QByteArray, QString)> done) {
    if (settings_.sayIntentionsApiKey.empty() || settings_.sayIntentionsDeveloperKey.empty()) {
        done({}, QStringLiteral("No SayIntentions keys in settings.json"));
        return;
    }
    QNetworkRequest r = request(url, kRunwayTimeoutMs);
    r.setRawHeader("X-Developer-Key", QByteArray::fromStdString(settings_.sayIntentionsDeveloperKey));
    QNetworkReply* reply = network_.get(r);
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        const QByteArray body = reply->readAll();
        // The error text can quote the URL, which holds the pilot key: say only that it failed.
        if (body.isEmpty() && reply->error() != QNetworkReply::NoError) {
            done({}, QStringLiteral("SayIntentions didn't answer"));
            return;
        }
        if (const std::string error = blocktime::atisError(body.toStdString()); !error.empty()) {
            done({}, "SayIntentions: " + QString::fromStdString(error));
            return;
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 400) {
            done({}, QStringLiteral("SayIntentions answered HTTP %1").arg(status));
            return;
        }
        done(body, {});
    });
}
