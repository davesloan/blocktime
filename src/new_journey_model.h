// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// New Journey and Edit legs (D-307, D-312, mockup m19 v4 screen 3): the form's draft, checked by checkDraft on every
// change, and its texts. Creating and saving go through two functions (AirlineSession's in the app), so tests can use
// a bare database. QML only displays.

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "catalog.h"
#include "journey_draft.h"
#include "sqlite_db.h"

class NewJourneyModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(bool editing READ editing NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)  // "New Journey" | "Edit legs · <name>"
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed)
    Q_PROPERTY(QStringList layouts READ layouts NOTIFY changed)  // the catalog's layouts, in its order
    Q_PROPERTY(int layoutIndex READ layoutIndex WRITE setLayoutIndex NOTIFY changed)
    Q_PROPERTY(bool layoutLocked READ layoutLocked NOTIFY changed)
    Q_PROPERTY(QString startIcao READ startIcao WRITE setStartIcao NOTIFY changed)
    Q_PROPERTY(QString startText READ startText NOTIFY changed)  // "Boston Logan · Ships 4 and 6 parked here"
    Q_PROPERTY(bool startLocked READ startLocked NOTIFY changed)
    Q_PROPERTY(QString firstNumber READ firstNumber WRITE setFirstNumber NOTIFY changed)
    Q_PROPERTY(QVariantList skipDigits READ skipDigits NOTIFY changed)  // 10 bools, digit 0 first
    Q_PROPERTY(bool numbersLocked READ numbersLocked NOTIFY changed)
    // {seq, from, to, airport, distance, number, connecting, canConnect, locked, warning, trailing} per leg, then one
    // trailing row to type the next airport.
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(QString totalText READ totalText NOTIFY changed)  // "5 legs · 6,000 nm"
    Q_PROPERTY(QVariantList checks READ checks NOTIFY changed)   // {ok, text}: the rules, then every refusal
    Q_PROPERTY(QString closeLoopText READ closeLoopText NOTIFY changed)  // "Close the loop → KBOS" or ""
    Q_PROPERTY(QString refusal READ refusal NOTIFY changed)  // the first thing stopping a save, "" when none
    Q_PROPERTY(bool canSave READ canSave NOTIFY changed)
    Q_PROPERTY(QString saveText READ saveText NOTIFY changed)  // "Create Journey" | "Save legs"
    Q_PROPERTY(bool loopClosed READ loopClosed NOTIFY changed)  // legs exist and the last ends at the start (D-316)
    Q_PROPERTY(bool canReverse READ canReverse NOTIFY changed)  // loopClosed and no leg locked (D-317)

public:
    using CreateFn = std::function<std::optional<std::int64_t>(const blocktime::JourneyDraft&, std::string*)>;
    using UpdateFn = std::function<bool(std::int64_t, const blocktime::JourneyDraft&, std::string*)>;

    NewJourneyModel(blocktime::db::Database& db, const blocktime::Catalog& catalog, CreateFn create, UpdateFn update,
                    QObject* parent = nullptr);

    bool editing() const { return editingId_.has_value(); }
    QString title() const;
    QString name() const { return QString::fromStdString(draft_.name); }
    void setName(const QString& name);
    QStringList layouts() const { return layouts_; }
    int layoutIndex() const { return layoutIndex_; }
    void setLayoutIndex(int index);
    bool layoutLocked() const;
    QString startIcao() const { return QString::fromStdString(draft_.startIcao); }
    void setStartIcao(const QString& icao);
    QString startText() const;
    bool startLocked() const { return anyLocked(); }
    QString firstNumber() const { return firstNumber_; }
    void setFirstNumber(const QString& text);
    QVariantList skipDigits() const;
    bool numbersLocked() const { return anyLocked(); }
    QVariantList rows() const;
    QString totalText() const;
    QVariantList checks() const;
    QString closeLoopText() const;
    QString refusal() const;
    bool canSave() const { return check_.ok(); }
    QString saveText() const;
    bool loopClosed() const;
    bool canReverse() const { return loopClosed() && !anyLocked(); }

    Q_INVOKABLE void clear();
    Q_INVOKABLE bool edit(qint64 journeyId);
    Q_INVOKABLE void setSkipDigit(int digit, bool on);
    // On the trailing row, adds a leg; an empty code on another row removes it. Codes are trimmed and upper-cased.
    Q_INVOKABLE void setLegDestination(int row, const QString& icao);
    Q_INVOKABLE void setConnecting(int row, bool on);
    Q_INVOKABLE void removeLeg(int row);
    Q_INVOKABLE void closeLoop();
    Q_INVOKABLE bool save();
    // Flies the loop the other way from the same start, chains kept; nothing unless canReverse (D-316, D-317).
    Q_INVOKABLE void reverseLegs();
    // New Journey filled from a journey: layout, start, legs, connecting legs and skipped digits; a blank name and the
    // offered starting number (D-316). False if it doesn't exist.
    Q_INVOKABLE bool cloneFrom(qint64 journeyId);

signals:
    void changed();
    void saved(qint64 journeyId);

private:
    void recheck();  // checkDraft over the draft, then changed()
    bool anyLocked() const;
    bool rowLocked(int row) const;

    blocktime::db::Database& db_;
    const blocktime::Catalog& catalog_;
    CreateFn create_;
    UpdateFn update_;
    QStringList layouts_;
    int layoutIndex_ = 0;
    QString firstNumber_;
    blocktime::JourneyDraft draft_;
    blocktime::DraftCheck check_;
    std::optional<std::int64_t> editingId_;
    bool shipOnIt_ = false;  // editing a journey a ship is on
    std::string saveError_;
};
