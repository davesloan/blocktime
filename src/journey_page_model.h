// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's page (milestone 19c, docs/journeys.md "Screens", D-314, mockup m19 v4 screen 2): the header with its
// state and tiles, the leg list (chains grouped, early flown legs folded), the selected leg's panel and the buttons for
// what the journey can do now. Every text is made here; QML only draws it.

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "journey_page.h"

class JourneyPageModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(qint64 journeyId READ journeyId NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString startIcao READ startIcao NOTIFY changed)
    Q_PROPERTY(QString startCity READ startCity NOTIFY changed)
    Q_PROPERTY(QString journeyState READ journeyState NOTIFY changed)
    Q_PROPERTY(QString pillText READ pillText NOTIFY changed)
    Q_PROPERTY(QString layoutText READ layoutText NOTIFY changed)
    Q_PROPERTY(QString legsText READ legsText NOTIFY changed)
    Q_PROPERTY(QString blockText READ blockText NOTIFY changed)
    Q_PROPERTY(QString profitText READ profitText NOTIFY changed)
    Q_PROPERTY(bool profitNegative READ profitNegative NOTIFY changed)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(int selectedRow READ selectedRow NOTIFY changed)
    Q_PROPERTY(QVariantMap detail READ detail NOTIFY changed)
    Q_PROPERTY(qint64 airplaneId READ airplaneId NOTIFY changed)
    Q_PROPERTY(bool canEdit READ canEdit NOTIFY changed)
    Q_PROPERTY(bool canDelete READ canDelete NOTIFY changed)
    Q_PROPERTY(bool canPause READ canPause NOTIFY changed)
    Q_PROPERTY(QString mainAction READ mainAction NOTIFY changed)
    Q_PROPERTY(QString mainText READ mainText NOTIFY changed)
    Q_PROPERTY(bool choosing READ choosing NOTIFY changed)
    Q_PROPERTY(QVariantList shipChoices READ shipChoices NOTIFY changed)
    Q_PROPERTY(QString noShipText READ noShipText NOTIFY changed)
    Q_PROPERTY(QString choiceText READ choiceText NOTIFY changed)
    Q_PROPERTY(bool confirmingDelete READ confirmingDelete NOTIFY changed)
    Q_PROPERTY(QString deleteQuestion READ deleteQuestion NOTIFY changed)
    Q_PROPERTY(QString deleteText READ deleteText NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QVariantMap rotation READ rotation NOTIFY changed)

public:
    using Load = std::function<std::optional<blocktime::JourneyPageFacts>(std::int64_t journeyId)>;
    // The store's actions, so tests can stand in for the database. Each returns false with `error` when refused.
    struct Actions {
        std::function<bool(std::int64_t journeyId, std::int64_t airplaneId, std::string* error)> start, resume;
        std::function<bool(std::int64_t journeyId, std::string* error)> pause, remove;
        // The flight planned now ("XLY 77 KSAN–KBFI"), "" when none: a click on a ship refuses before it writes,
        // since the form can't open while another flight is planned. Unset: none.
        std::function<std::string()> plannedFlight;
        // A complete journey's rotation (milestone 21, D-328): ships join, pause, resume and leave; belly cargo on/off.
        std::function<bool(std::int64_t journeyId, std::int64_t airplaneId, std::string* error)> assign;
        std::function<bool(std::int64_t airplaneId, std::string* error)> pauseShip, resumeShip, removeShip;
        std::function<bool(std::int64_t journeyId, bool on, std::string* error)> bellyCargo;
    };

    // `airlineIcao` goes in front of flight numbers ("XLY 1205").
    JourneyPageModel(Load load, Actions actions, QString airlineIcao, QObject* parent = nullptr);

    // Reads the journey and shows it, on its next leg (flying, paused) or the whole journey. False if it's gone.
    Q_INVOKABLE bool open(qint64 journeyId);
    // Reads it again, keeping the selected leg and the fold.
    Q_INVOKABLE void reload();
    Q_INVOKABLE void select(int row);
    Q_INVOKABLE void unfold();  // shows every leg until the page is opened again
    Q_INVOKABLE void selectLeg(int legIndex);  // the leg's row (0-based leg), unfolding if it's folded away

    // Start and Resume (D-314): the main button opens a choice of ships; picking one attaches it.
    Q_INVOKABLE void chooseShip();
    Q_INVOKABLE void cancelChoice();
    Q_INVOKABLE bool pickShip(qint64 airplaneId);  // start or resume by state
    Q_INVOKABLE bool pause();
    // Delete asks first, in place.
    Q_INVOKABLE void askDelete();
    Q_INVOKABLE void cancelDelete();
    Q_INVOKABLE bool confirmDelete();
    // A parked ship clicked on a leg (D-316, D-317): starts (planned) or resumes (paused) the journey with it, or
    // nothing (flying, its own ship), then asks for the dispatch form for that leg. Refused, with `message`, when the
    // ship isn't clickable there or the store refuses.
    Q_INVOKABLE bool flyLeg(int legIndex, qint64 airplaneId);

    // The rotation (milestone 21): Assign ship opens a choice of the ships that can join; each action writes through
    // Actions and emits journeyChanged (the app refreshes and asks the rotation worker to run now). Refused: message.
    Q_INVOKABLE void chooseRotationShip();
    Q_INVOKABLE void cancelRotationChoice();
    Q_INVOKABLE bool assignShip(qint64 airplaneId);
    Q_INVOKABLE bool pauseShip(qint64 airplaneId);
    Q_INVOKABLE bool resumeShip(qint64 airplaneId);
    Q_INVOKABLE bool removeShip(qint64 airplaneId);
    Q_INVOKABLE bool setBellyCargo(bool on);
    // The rotation worker's problem ("" when none), shown in the rotation's section.
    void setRotationProblem(const QString& problem);

    qint64 journeyId() const;
    QString name() const;
    QString startIcao() const;
    QString startCity() const;
    QString journeyState() const;  // "flying", "paused", "planned", "complete"
    QString pillText() const;
    QString layoutText() const;  // "737-800 Premium · 160 seats, always full"
    QString legsText() const;    // "13 / 32"
    QString blockText() const;   // the flown legs' block, "27:40"
    QString profitText() const;  // the flown legs' total, "$84.2k"
    bool profitNegative() const;
    // In display order: {kind: "whole"}, {kind: "fold", text}, {kind: "chain", text, group} before a chain's legs, and
    // {kind: "leg", leg (0-based), group, seq, route, connecting, inChain, state: "flown"|"next"|"todo", sub, money,
    // moneyNegative, ships: [{airplaneId, text: "Ship 4", clickable}]} (ships parked at a leg to fly's origin, D-317).
    // group: the 0-based legs a hover over the row lights up on the map, its whole chain if it's in one (D-320).
    QVariantList rows() const { return rows_; }
    int selectedRow() const { return selectedRow_; }
    // The selected row's panel, by kind:
    // whole: {kind, mapLegs, progress, where, routeLegs};
    // flown: {kind, eyebrow, title, sub, logFlightId, times: [{k, v}], ground: [{k, v, estimated}],
    //         money: [{k, v, negative, bold}]};
    // toFly: {kind, eyebrow, title, sub, loadHeading, load: [{k, v}], loadNote, block, ground, moneyHeading, money,
    //         moneyNote, leg (0-based), ships, shipsText ("Parked at KBOI:", "" with no ships), routeLegs}.
    // routeLegs (D-317), for RouteMap on the tiles: [{leg, line: [QGeoCoordinate], dots: [QGeoCoordinate], runs}] per
    // leg shown, along great circles. A flown leg has a line (a point per 50 nm, at least 2), a leg to fly dots: the
    // whole loop about 300 in all, a leg to fly alone 41. runs: a flown leg's stored track in altitude bands,
    // [{band, path}] as FlightListModel.trackRuns (D-327); empty without one, when the line is drawn instead.
    QVariantMap detail() const;

    qint64 airplaneId() const;  // the ship on the journey, 0 with none
    bool canEdit() const;
    bool canDelete() const;
    bool canPause() const;
    QString mainAction() const;  // "start", "continue", "yourFlight", "resume" or ""
    QString mainText() const;
    bool choosing() const { return choosing_; }
    QVariantList shipChoices() const;  // [{airplaneId, text: "Ship 4 at KBOS"}]
    QString noShipText() const;        // why no ship can, when there's none; "" otherwise
    QString choiceText() const;        // "Start with:", "Resume with:", or noShipText
    bool confirmingDelete() const { return confirmingDelete_; }
    QString deleteQuestion() const;
    QString deleteText() const;
    QString message() const { return message_; }
    // {shown, problem, canAssign, assignText, choosing, choices: [{airplaneId, text}], offersBellyCargo, bellyCargo,
    //  shipsText ("2 of 3 ships"), ships: [{airplaneId, text, state ("active"|"paused"|"removing"), canPause,
    //  canResume, canRemove}], days: [{text ("Fri 4 Dec"), sub ("7 legs · 6 on time"), money ("+$2,940"), negative,
    //  legs: [{text ("XLY 1301 KSLC–KPHX"), sub ("Ship 3 · 6:20 AM–8:05 AM · 25 min late"), money, negative,
    //  late}]}]}; shown false for a journey that isn't complete.
    QVariantMap rotation() const;

signals:
    void changed();
    void journeyChanged();  // an action wrote: the app refreshes the list and Fleet
    void deleted();
    void flyRequested(qint64 airplaneId, int legIndex);  // open Your Flight's form for this leg

private:
    void build();
    int rowOfLeg(std::size_t leg) const;  // -1 when folded away
    std::optional<std::size_t> selectedLeg() const;
    QVariantList legShips(std::size_t leg) const;
    QVariantList routeLegs(std::optional<std::size_t> onlyLeg) const;

    Load load_;
    Actions actions_;
    QString airlineIcao_;
    std::optional<blocktime::JourneyPageFacts> facts_;
    QVariantList rows_;
    int selectedRow_ = 0;
    bool unfolded_ = false;
    bool choosing_ = false, confirmingDelete_ = false, choosingRotation_ = false;
    QString rotationProblem_;
    bool rotationAction(const std::function<bool(std::string*)>& act);
    QString message_;
};
