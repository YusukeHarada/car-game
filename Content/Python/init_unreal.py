# Unreal runs this file when the editor opens the project. It prepares the
# cars and scenery once; later starts find them already there.
import unreal

import carassets

_handle = None


def _tick(_delta):
    global _handle
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    carassets.prepare_if_needed()


if not unreal.SystemLibrary.is_unattended():
    _handle = unreal.register_slate_post_tick_callback(_tick)
