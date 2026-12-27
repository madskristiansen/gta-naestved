"""Imports the car radio's music (Kevin MacLeod, CC BY 4.0) made ready by pipeline/radio_wav.py."""
import unreal, os, glob
S = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src/radio")); D = "/Game/Radio"; EL = unreal.EditorAssetLibrary; T = unreal.AssetToolsHelpers.get_asset_tools(); n = 0
for f in sorted(glob.glob(S + "/*.wav")):
    k = os.path.basename(f)[:-4]; t = unreal.AssetImportTask(); t.filename = f; t.destination_path = D; t.destination_name = k; t.automated = t.replace_existing = t.save = True; T.import_asset_tasks([t]); a = unreal.load_asset(D + "/" + k); assert a, k; a.set_editor_property("sound_asset_compression_type", unreal.SoundAssetCompressionType.BINK_AUDIO); a.set_editor_property("compression_quality", 45); EL.save_loaded_asset(a); n += 1; unreal.log_warning("DK radio %s %.0f s" % (k, a.get_editor_property("duration")))
unreal.log_warning("DK radio done %d" % n)
