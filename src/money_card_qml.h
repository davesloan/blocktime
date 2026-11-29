// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The money card's parts as QML reads them (D-234, D-235): the split-flap board's rows, the ring's slices and the
// ring's centre. Shared by the dispatch report (DispatchModel) and the Flight Summary (FlightListModel), so both draw
// the same numbers the same way.

#pragma once

#include <map>
#include <string>
#include <vector>

#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "dispatch_report.h"
#include "pricing.h"

QString toneName(blocktime::BoardRow::Tone tone);  // "income", "cost", "profit", "loss"

// Each row as {id, text, valueStart, tone, changed, tag}: `tags` by board id ("+$30"), "" where none.
QVariantList boardRowsToQml(const std::vector<blocktime::BoardRow>& rows, const std::map<std::string, std::string>& tags,
                            bool changed);

// {loss, slices: [{id, family, label, amountText, shade, start, sweep}]}.
QVariantMap ringToQml(const blocktime::Preview& p);

// The ring's centre with `selectedId` selected ("" for none): {label, value, sub, tone}.
QVariantMap moneyCenter(const blocktime::Preview& p, const std::string& selectedId);

const blocktime::MoneyLine* findMoneyLine(const blocktime::Preview& p, const std::string& id);
