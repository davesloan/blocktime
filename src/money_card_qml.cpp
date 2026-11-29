// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "money_card_qml.h"

#include <cmath>

#include "money.h"

using namespace blocktime;

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

Cents incomeOf(const Preview& p) {
    Cents sum = 0;
    for (const MoneyLine& m : p.income) sum += m.cents;
    return sum;
}

Cents costsOf(const Preview& p) {
    Cents sum = 0;
    for (const MoneyLine& m : p.costs) sum -= m.cents;
    return sum;
}

}  // namespace

QString toneName(BoardRow::Tone tone) {
    switch (tone) {
        case BoardRow::Tone::Income: return "income";
        case BoardRow::Tone::Cost: return "cost";
        case BoardRow::Tone::Profit: return "profit";
        case BoardRow::Tone::Loss: return "loss";
    }
    return "cost";
}

const MoneyLine* findMoneyLine(const Preview& p, const std::string& id) {
    for (const auto* lines : {&p.income, &p.costs}) {
        for (const MoneyLine& m : *lines) {
            if (m.category == id) return &m;
        }
    }
    return nullptr;
}

QVariantList boardRowsToQml(const std::vector<BoardRow>& rows, const std::map<std::string, std::string>& tags,
                            bool changed) {
    QVariantList out;
    for (const BoardRow& r : rows) {
        const auto tag = tags.find(r.id);
        out << QVariantMap{{"id", q(r.id)},
                           {"text", q(boardText(r))},
                           {"valueStart", 20 - static_cast<int>(r.value.size())},
                           {"tone", toneName(r.tone)},
                           {"changed", changed},
                           {"tag", tag == tags.end() ? QString() : q(tag->second)}};
    }
    return out;
}

QVariantMap ringToQml(const Preview& p) {
    QVariantList slices;
    const Ring r = ring(p);
    std::map<std::string, int> shades;  // the slice's place in its colour family
    for (const RingSlice& s : r.slices) {
        const MoneyLine* line = findMoneyLine(p, s.id);
        const std::string label = s.id == "profit" ? "Profit" : boardLabel(s.id, line ? line->label : s.id);
        slices << QVariantMap{{"id", q(s.id)},
                              {"family", q(s.family)},
                              {"label", q(label)},
                              {"amountText", q(s.id == "profit" ? formatMoneyFull(s.cents) : formatMoneyFull(-s.cents))},
                              {"shade", shades[s.family]++},
                              {"start", s.start},
                              {"sweep", s.sweep}};
    }
    return {{"loss", r.loss}, {"slices", slices}};
}

QVariantMap moneyCenter(const Preview& p, const std::string& selectedId) {
    const bool loss = ring(p).loss;
    if (const MoneyLine* m = findMoneyLine(p, selectedId)) {
        QString sub;
        if (m->cents > 0) {
            sub = "the whole circle";
        } else if (const Cents circle = loss ? costsOf(p) : incomeOf(p); circle > 0) {
            const long long percent = std::llround(100.0 * static_cast<double>(-m->cents) / static_cast<double>(circle));
            sub = QString::number(percent) + (loss ? "% of the costs" : "% of the fares");
        }
        return {{"label", q(boardLabel(m->category, m->label))},
                {"value", q(boardValue(m->cents, m->cents > 0 ? BoardRow::Tone::Income : BoardRow::Tone::Cost))},
                {"sub", sub},
                {"tone", m->cents > 0 ? "income" : "cost"}};
    }
    return {{"label", p.totalCents < 0 ? QStringLiteral("Loss") : QStringLiteral("Profit")},
            {"value", q(formatMoneyFull(p.totalCents))},
            {"sub", loss ? "on " + q(formatMoneyFull(costsOf(p))) + " costs"
                         : "of " + q(formatMoneyFull(incomeOf(p))) + " fares"},
            {"tone", p.totalCents < 0 ? "loss" : "profit"}};
}
