// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Qt Location's osm plugin on CARTO Dark Matter tiles (D-059), shared by every map. CARTO's terms: our own User-Agent;
// tiles cached on this PC only (the app prunes the cache at startup); no bulk download (prefetching is limited to one
// neighbouring zoom level). The map showing it keeps CARTO's credit line visible.

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtLocation

Plugin {
    id: plugin

    // Full tile URL with %z/%x/%y and the key. Never shown or logged.
    required property string tileUrl
    required property string cacheDir
    required property string userAgent

    name: "osm"

    PluginParameter { name: "osm.useragent"; value: plugin.userAgent }
    PluginParameter { name: "osm.mapping.custom.host"; value: plugin.tileUrl }
    PluginParameter { name: "osm.mapping.custom.mapcopyright"; value: "CARTO" }
    PluginParameter { name: "osm.mapping.custom.datacopyright"; value: "OpenStreetMap contributors" }
    // Don't ask Qt's own server for its provider list: only the custom URL is used.
    PluginParameter { name: "osm.mapping.providersrepository.disabled"; value: true }
    PluginParameter { name: "osm.mapping.cache.directory"; value: plugin.cacheDir }
    PluginParameter { name: "osm.mapping.cache.disk.cost_strategy"; value: "bytesize" }
    PluginParameter { name: "osm.mapping.cache.disk.size"; value: Theme.mapCacheDiskBytes }
    PluginParameter { name: "osm.mapping.cache.memory.cost_strategy"; value: "bytesize" }
    PluginParameter { name: "osm.mapping.cache.memory.size"; value: Theme.mapCacheMemoryBytes }
    PluginParameter { name: "osm.mapping.cache.texture.cost_strategy"; value: "bytesize" }
    PluginParameter { name: "osm.mapping.cache.texture.size"; value: Theme.mapCacheTextureBytes }
    PluginParameter { name: "osm.mapping.prefetching_style"; value: "OneNeighbourLayer" }
}
