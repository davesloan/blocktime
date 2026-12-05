// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The rotation worker (D-330): it moves the ships on, but never while Dave records.

#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include "catalog.h"
#include "flight_logs.h"
#include "rotation_fixture.h"
#include "rotation_store.h"
#include "rotation_worker.h"

using namespace blocktime;

namespace {

class RotationWorkerTest : public test::RotationFixture {
protected:
    void SetUp() override {
        RotationFixture::SetUp();
        std::string error;
        ASSERT_TRUE(assignShip(db_, journeyId_, 3, "2026-12-04T10:00:00Z", &error)) << error;
        dir_ = std::filesystem::temp_directory_path() / "blocktime-rotation-worker";
        std::filesystem::remove_all(dir_);
        std::filesystem::create_directories(flightsDir(dir_ / "events"));
        ASSERT_TRUE(db_.exec("VACUUM INTO '" + (dir_ / "blocktime.db").generic_string() + "'"));
    }
    void TearDown() override { std::filesystem::remove_all(dir_); }

    void writeFlight(bool finished) {
        std::ofstream out(flightsDir(dir_ / "events") / "flight-2026-12-04T120000Z-p1.jsonl", std::ios::binary);
        out << R"({"ts":"2026-12-04T12:00:00.000Z","type":"flight_accepted","data":{}})" << "\n";
        if (finished) out << R"({"ts":"2026-12-04T15:00:00.000Z","type":"flight_finished","data":{}})" << "\n";
    }
    int daysInFile() {
        std::string error;
        auto d = db::Database::open(dir_ / "blocktime.db", &error);
        EXPECT_TRUE(d.has_value()) << error;
        db::Statement q(*d, "SELECT COUNT(*) FROM ship_day");
        return q.next() ? static_cast<int>(q.integer(0)) : -1;
    }

    std::filesystem::path dir_;
};

TEST_F(RotationWorkerTest, SkipsWhileRecording) {
    writeFlight(false);
    {
        RotationWorker worker(dir_ / "blocktime.db", dir_ / "events", BLOCKTIME_SOURCE_DIR "/config/rates.yaml",
                              BLOCKTIME_SOURCE_DIR "/config/rotations.yaml",
                              loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr),
                              [] { return parseInstant("2026-12-04T13:00:00Z").value(); });
        int emitted = 0, days = 0;
        QObject::connect(&worker, &RotationWorker::advanced, [&](int, int, int d) {
            ++emitted;
            days += d;
        });
        worker.advance();
        EXPECT_EQ(emitted, 0);
        EXPECT_TRUE(worker.paused());
        writeFlight(true);
        worker.advance();
        EXPECT_EQ(emitted, 1);
        EXPECT_GE(days, 1);
        EXPECT_FALSE(worker.paused());
    }
    EXPECT_GE(daysInFile(), 1);
}

TEST_F(RotationWorkerTest, ProblemWithoutConfig) {
    RotationWorker worker(dir_ / "blocktime.db", dir_ / "events", BLOCKTIME_SOURCE_DIR "/config/rates.yaml",
                          dir_ / "missing-rotations.yaml",
                          loadCatalogDir(BLOCKTIME_SOURCE_DIR "/data/aircraft", nullptr),
                          [] { return parseInstant("2026-12-04T13:00:00Z").value(); });
    QString problem;
    QObject::connect(&worker, &RotationWorker::problem, [&](const QString& p) { problem = p; });
    worker.advance();
    EXPECT_TRUE(problem.contains("rotations.yaml")) << problem.toStdString();
    EXPECT_EQ(daysInFile(), 0);
}

}  // namespace
