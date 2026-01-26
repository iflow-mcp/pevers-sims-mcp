# Modding Notes

I bought the game, but in order to mod it you need to circumvent DRM. So I'm now working with the cracked version by Anadius.

Location of the game: `C:\The Sims 1 - Legacy Collection\sims.exe`

You must run `editbin` to prevent ASLR

```
RenderLotWorld
├── BeginProfilingMarker("UW::Static")
├── RenderLotFloorTilesWithDirtyRegions (static floor tiles)
├── BeginProfilingMarker("UW::ClearComposition")
│   ├── IsRenderingEnabled
│   └── IsCompositionEnabled
├── RenderTerrainDecorations
├── GetFloatingInfoPanelBounds (if info panel enabled)
│   └── DrawDebugRectangle (selection highlight)
├── BeginProfilingMarker("UW::RenderPeople")
│   └── RenderPeopleList
│       └── RenderPerson (for each sim)
├── BeginProfilingMarker("UW::Dynamic")
│   └── RenderDynamicObjects (furniture, items)
├── GetCursorSelectionData
│   ├── AddCursorHighlightArea
│   └── RenderCursorHighlights
├── EnableRenderingState
├── RenderCursorIfActive
│   └── RenderCursor
└── DisableRenderingState
```
