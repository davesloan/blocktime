// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The in-flight panel's data (D-194..D-198, D-203), from block out to block in, on Live and in the replay window:
// the lamps, the gauges, the ATC card and the phase's readouts. The logic is in plain C++ (lamps.h, atc_card.h,
// inflight_readouts.h, altitude_face.h); this turns it into QML properties.

#pragma once

#include <chrono>
#include <optional>
#include <string>

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <nlohmann/json.hpp>

#include "altitude_face.h"
#include "atc_card.h"
#include "lamps.h"
#include "flight_source.h"
#include "preflight_log.h"
#include "recorder_bridge.h"

class InFlightModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")

    // From block out until Finish Flight after block in (0.15.1); a flight settled at startup goes straight to its summary
    Q_PROPERTY(bool visible READ visible NOTIFY changed)
    Q_PROPERTY(bool finishable READ finishable NOTIFY changed)      // after block in, until Finish Flight: the button
    Q_PROPERTY(bool animate READ animate NOTIFY animateChanged)     // false while a replay catches up: nothing flips
    // [{name: "BEACON", lens: "red"|"white"|"amber"|"green", known, lit, wrong}]: the left stack (BEACON, STROBE,
    // LANDING), then the right (SEAT BELTS, APU, GEAR DN). ALT STD isn't shown (milestone 20, D-323).
    Q_PROPERTY(QVariantList lamps READ lamps NOTIFY changed)
    Q_PROPERTY(bool flashOn READ flashOn NOTIFY flashChanged)       // toggles every second while a lamp is wrong
    Q_PROPERTY(QString speedFace READ speedFace NOTIFY changed)     // "gs" on the ground below 40 kt, else "ias"
    Q_PROPERTY(double speedKt READ speedKt NOTIFY changed)
    Q_PROPERTY(QString machText READ machText NOTIFY changed)       // ".78"; "" low down
    // The amber bug: VREF from Approach to touchdown, else the plan's cruise IAS in cruise (D-213); -1: none
    Q_PROPERTY(double speedBugKt READ speedBugKt NOTIFY changed)
    Q_PROPERTY(double altitudeFt READ altitudeFt NOTIFY changed)
    Q_PROPERTY(QString altimeterSetting READ altimeterSetting NOTIFY changed)  // "STD", "30.09", "1013"; ""
    Q_PROPERTY(QString altitudeFace READ altitudeFace NOTIFY changed)          // "altimeter" or "radio" (D-203)
    Q_PROPERTY(double aglFt READ aglFt NOTIFY changed)
    Q_PROPERTY(double vsFpm READ vsFpm NOTIFY changed)
    Q_PROPERTY(double fuelLb READ fuelLb NOTIFY changed)
    Q_PROPERTY(double fuelScaleLb READ fuelScaleLb NOTIFY changed)  // the block-out fuel rounded up to 6,000 lb
    Q_PROPERTY(double lowFuelLb READ lowFuelLb NOTIFY changed)      // the plan's final reserve; 0 = no arc
    Q_PROPERTY(QString fuelText READ fuelText NOTIFY changed)       // "7,410": the gauge's window
    Q_PROPERTY(double planFuelLb READ planFuelLb NOTIFY changed)    // the plan's fuel here: the gauge's bug; -1 = none
    // [{title, value, aside, latest, spacer}]: aside is the local time when the slot has no qualifier
    Q_PROPERTY(QVariantList atcSlots READ atcSlots NOTIFY changed)
    // The odometer counters (milestone 20): the latest sample's values, the fuel endurance in whole minutes.
    Q_PROPERTY(bool hasValues READ hasValues NOTIFY changed)          // a sample has come: before it the wheels are blank
    Q_PROPERTY(double iasKt READ iasKt NOTIFY changed)
    Q_PROPERTY(double gsKt READ gsKt NOTIFY changed)
    Q_PROPERTY(double machHundredths READ machHundredths NOTIFY changed)  // Mach × 100
    Q_PROPERTY(int enduranceMin READ enduranceMin NOTIFY changed)    // fuelRemainingMinutes; -1 = none (blank wheels)
    Q_PROPERTY(QString phaseTitle READ phaseTitle NOTIFY changed)   // "DEPARTURE", "CLIMB", … "LANDED"
    // [{title, value, unit, tag, flagged, words, wide, ticks, stars}]
    Q_PROPERTY(QVariantList readouts READ readouts NOTIFY changed)

public:
    // vipAttendantsTimes: rates.yaml's VIP flight attendant multiple, for SOULS. The predictions (D-192) are the
    // bridge's LiveFlight's; without a plan's times the prediction readouts show a dash and the plan's bugs don't show.
    // Sets the bridge's flight source to `planned` (RecorderBridge::setFlightSource).
    InFlightModel(RecorderBridge& bridge, FlightSource& planned, int vipAttendantsTimes, QObject* parent = nullptr);

    // A burst of lines (a replay seek or restart) goes between these: animate is off from the first, and comes back
    // on only after everything the burst queued (the cards' Qt.callLater checks) has run, so nothing flips (D-198).
    void beginCatchUp();
    void endCatchUp();
    void setFlashInterval(std::chrono::milliseconds interval);  // 1 s in the app (D-195); tests use less

    bool visible() const;
    bool finishable() const { return finishable_; }
    // Finish Flight (0.15.1): Dave has shut down and deboarded; the arrival view gives way to the summary.
    Q_INVOKABLE void finishFlight();
    bool animate() const { return animate_; }
    QVariantList lamps() const { return lamps_; }
    bool flashOn() const { return flashOn_; }
    QString speedFace() const;
    double speedKt() const;
    QString machText() const;
    double speedBugKt() const;
    bool hasValues() const { return bridge_.hasSample(); }
    double iasKt() const { return bridge_.iasKt(); }
    double gsKt() const { return bridge_.gsKt(); }
    double machHundredths() const { return bridge_.lastSample().mach * 100.0; }
    int enduranceMin() const;
    double altitudeFt() const { return bridge_.altitudeFt(); }
    QString altimeterSetting() const;
    QString altitudeFace() const { return face_.radio() ? QStringLiteral("radio") : QStringLiteral("altimeter"); }
    double aglFt() const { return bridge_.lastSample().altitudeAglFt; }
    double vsFpm() const { return bridge_.vsFpm(); }
    double fuelLb() const { return bridge_.fuelLb(); }
    double fuelScaleLb() const;
    double lowFuelLb() const;
    QString fuelText() const;
    double planFuelLb() const;
    QVariantList atcSlots() const { return atcSlots_; }
    QString phaseTitle() const { return phaseTitle_; }
    QVariantList readouts() const { return readouts_; }

signals:
    void changed();
    void animateChanged();
    void flashChanged();

private:
    void refreshFlight();
    void onFlightEvent(const QString& type, const QVariantMap& data);
    void onBlockEvent(const QString& type);
    void onSample();
    void rebuild();  // the lists from the parts, then `changed`
    void onTick();  // rebuilds only when what the panel shows of the predictions changed
    const blocktime::PlannedFlightView& flight() const;  // LiveFlight's, or an empty one
    std::string phase() const;  // LiveFlight's phase; before the first, "pushback" after block out, else "at_gate"

    // What the panel shows of LiveFlight's predictions, formatted.
    struct Predicted {
        std::optional<int> tocNm, todNm, fuelAtLandingLb, planLandingFuelLb, planFuelLb, cruiseSpeedKt;
        std::string tocTime, todTime, landingTime, planLandingTime;
        bool operator==(const Predicted&) const = default;
    };
    Predicted predicted() const;

    RecorderBridge& bridge_;
    FlightSource& planned_;
    Predicted predicted_;
    int vipAttendantsTimes_;
    bool hasFlight_ = false;  // the source has a flight on show
    std::string shownKey_;    // plannedAt|origin of the flight the lamps, face and card were started for
    bool finishable_ = false;  // block in happened and Finish Flight hasn't been clicked
    blocktime::LampBoard board_;
    blocktime::AtcCard card_;
    blocktime::AltitudeFace face_;
    bool onFinal_ = false;
    std::optional<nlohmann::json> cockpit_, altimeter_, destinationAtis_, latestAtis_, touchdown_;
    std::optional<int> stars_;
    std::string gate_;
    QTimer flash_;
    QTimer tick_;  // once a second: the estimates move with the clock
    bool flashOn_ = true, animate_ = false, catchingUp_ = false;
    QVariantList lamps_, atcSlots_, readouts_;
    QString phaseTitle_;
};
