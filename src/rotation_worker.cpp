// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_worker.h"

#include <iostream>

#include <QTimer>

#include "flight_logs.h"
#include "rates.h"
#include "rotation_config.h"
#include "rotation_engine.h"

RotationWorker::RotationWorker(std::filesystem::path database, std::filesystem::path logDir,
                               std::filesystem::path ratesFile, std::filesystem::path configFile,
                               blocktime::Catalog catalog, Clock clock, bool defaultsIfMissing, QObject* parent)
    : QObject(parent),
      databaseFile_(std::move(database)),
      logDir_(std::move(logDir)),
      ratesFile_(std::move(ratesFile)),
      configFile_(std::move(configFile)),
      catalog_(std::move(catalog)),
      clock_(std::move(clock)),
      defaultsIfMissing_(defaultsIfMissing) {}

RotationWorker::~RotationWorker() = default;

void RotationWorker::start() {
    timer_ = new QTimer(this);
    timer_->setInterval(60'000);
    connect(timer_, &QTimer::timeout, this, &RotationWorker::advance);
    timer_->start();
    advance();
}

void RotationWorker::setProblem(const QString& text) {
    if (text == problem_) return;
    problem_ = text;
    if (!text.isEmpty()) std::cerr << "Rotations: " << text.toStdString() << std::endl;  // errors.log
    emit problem(text);
}

void RotationWorker::advance() {
    paused_ = blocktime::recordingOpen(logDir_);
    if (paused_) return;  // nothing moves while Dave records (D-330); catch-up runs after
    std::string error;
    std::optional<blocktime::RotationConfig> config = blocktime::readRotationConfig(configFile_, &error);
    if (!config && defaultsIfMissing_ && !std::filesystem::exists(configFile_)) config = blocktime::RotationConfig{};
    if (!config) return setProblem(QString::fromStdString(error) + ". Rotations don't fly without it.");
    const auto rates = blocktime::loadRates(ratesFile_, &error);
    if (!rates) return setProblem(QString::fromStdString(error) + ". Rotations wait for it.");
    if (!db_) {
        db_ = blocktime::db::Database::open(databaseFile_, &error);
        if (!db_ || !db_->exec("PRAGMA foreign_keys = ON", &error)) {
            db_.reset();
            return setProblem(QString::fromStdString("Can't open the airline for rotations: " + error));
        }
    }
    blocktime::RotationEngine engine(*db_, catalog_);  // one a tick: it reads the rotations' facts afresh
    const auto step = engine.advanceTo(clock_(), *rates, *config, &error);
    if (!step) return setProblem(QString::fromStdString(error));
    setProblem({});
    if (step->changed()) emit advanced(step->legsDeparted, step->legsSettled, step->daysMade);
}
