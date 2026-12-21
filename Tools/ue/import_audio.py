"""Import every WAV in Tools/audio/out as a SoundWave under /Game/Totalled/Audio.

Run headless:
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>" -unattended -nosplash
Asset name = file name without extension. Files whose name ends in _loop get SoundWave.looping = True.
Safe to re-run: existing assets are replaced. One log line per asset starts with TOTALLED_AUDIO.
"""
import glob
import os

import unreal

DEST_DIR = "/Game/Totalled/Audio"

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def source_dir():
    try:
        here = os.path.dirname(os.path.abspath(__file__))
        cand = os.path.normpath(os.path.join(here, "..", "audio", "out"))
        if os.path.isdir(cand):
            return cand
    except NameError:
        pass
    return os.path.normpath(os.path.join(unreal.Paths.project_dir(), "Tools", "audio", "out"))


def make_task(path):
    task = unreal.AssetImportTask()
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    task.save = True
    task.filename = path
    task.destination_path = DEST_DIR
    task.destination_name = os.path.splitext(os.path.basename(path))[0]
    task.factory = unreal.SoundFactory()
    return task


def main():
    src = source_dir()
    files = sorted(glob.glob(os.path.join(src, "*.wav")))
    unreal.log(f"TOTALLED_AUDIO source {src} ({len(files)} wav files)")
    if not files:
        unreal.log_error("TOTALLED_AUDIO no wav files found, run Tools/audio/build_audio.py first")
        return
    eal.make_directory(DEST_DIR)

    tasks = [make_task(f) for f in files]
    asset_tools.import_asset_tasks(tasks)

    ok = failed = 0
    for task in tasks:
        name = task.destination_name
        path = f"{DEST_DIR}/{name}"
        asset = eal.load_asset(path) if eal.does_asset_exist(path) else None
        if asset is None:
            unreal.log_error(f"TOTALLED_AUDIO FAILED {path} from {task.filename}")
            failed += 1
            continue
        loop = name.endswith("_loop")
        asset.set_editor_property("looping", loop)
        eal.save_asset(path, only_if_is_dirty=False)
        unreal.log(f"TOTALLED_AUDIO imported {path} looping={loop} duration={asset.get_editor_property('duration'):.2f}s")
        ok += 1
    unreal.log(f"TOTALLED_AUDIO import complete: {ok} ok, {failed} failed")


main()
