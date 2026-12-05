// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The dark map tiles (D-059): the osm plugin on the custom CARTO URL, with its disk and memory caches. Shared by
// RouteMap and the Flight Board's FleetMap. The URL holds the key: never shown or logged.

import QtQuick
import QtLocation
// Explicit, so hot reload from the source folder still sees the module (D-055); nothing here uses it yet.
import BlockTime  // qmllint disable unused-imports

Plugin {
    id: tiles

    required property string tileUrl
    required property string cacheDir
    required property string userAgent

    name: "osm"

    PluginParameter { name: "osm.useragent"; value: tiles.userAgent }
    PluginParameter { name: "osm.mapping.custom.host"; value: tiles.tileUrl }
    PluginParameter { name: "osm.mapping.custom.mapcopyright"; value: "CARTO" }
    PluginParameter { name: "osm.mapping.custom.datacopyright"; value: "OpenStreetMap contributors" }
    // Don't ask Qt's own server for its provider list: only the custom URL is used.
    PluginParameter { name: "osm.mapping.providersrepository.disabled"; value: true }
    PluginParameter { name: "osm.mapping.cache.directory"; value: tiles.cacheDir }
    PluginParameter { name: "osm.mapping.cache.disk.cost_strategy"; value: "bytesize" }
    PluginParameter { name: "osm.mapping.cache.disk.size"; value: 104857600 }     // 100 MB
    PluginParameter { name: "osm.mapping.cache.memory.cost_strategy"; value: "bytesize" }
    PluginParameter { name: "osm.mapping.cache.memory.size"; value: 16777216 }    // 16 MB
    PluginParameter { name: "osm.mapping.cache.texture.cost_strategy"; value: "bytesize" }
    PluginParameter { name: "osm.mapping.cache.texture.size"; value: 33554432 }   // 32 MB
    PluginParameter { name: "osm.mapping.prefetching_style"; value: "OneNeighbourLayer" }
}
