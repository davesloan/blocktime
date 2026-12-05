// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The background airline's thread (D-330): one worker with one minute timer and its own database connection runs
// the rotation engine. It waits while Dave records (recordingOpen, from flight_accepted to flight_finished) and tells
// the screens what changed through queued signals; it never touches their objects.

#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <optional>

#include <QObject>
#include <QString>

#include "catalog.h"
#include "sqlite_db.h"

class QTimer;

class RotationWorker : public QObject {
    Q_OBJECT

public:
    using Clock = std::function<std::chrono::sys_seconds()>;

    // `defaultsIfMissing`: --demo's scratch copy flies with the built-in numbers when it has no rotations.yaml.
    RotationWorker(std::filesystem::path database, std::filesystem::path logDir, std::filesystem::path ratesFile,
                   std::filesystem::path configFile, blocktime::Catalog catalog, Clock clock,
                   bool defaultsIfMissing = false, QObject* parent = nullptr);
    ~RotationWorker() override;

    bool paused() const { return paused_; }  // the last advance waited for a recording

public slots:
    void start();    // on the worker thread: the 60 s timer, then one advance
    void advance();  // also called (queued) after Assign and Resume, so the ship is planned at once (D-329)

signals:
    void advanced(int legsDeparted, int legsSettled, int daysMade);  // only when something changed
    void problem(const QString& text);  // why it can't run ("" once it can again); sent when it changes

private:
    void setProblem(const QString& text);

    std::filesystem::path databaseFile_, logDir_, ratesFile_, configFile_;
    blocktime::Catalog catalog_;
    Clock clock_;
    bool defaultsIfMissing_ = false;
    std::optional<blocktime::db::Database> db_;
    QTimer* timer_ = nullptr;
    QString problem_;
    bool paused_ = false;
};
