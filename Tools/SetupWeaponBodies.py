import unreal

DATA = "/Game/FPS/Data"
MODELS = "/Game/FPS/Models"
KIT = "/Game/FPS/Kit"


def log(message):
    unreal.log("WEAPON_BODY_SETUP " + message)


def load(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if not asset:
        raise RuntimeError("Missing asset: " + path)
    return asset


def copy_asset(source, destination):
    if unreal.EditorAssetLibrary.does_asset_exist(destination):
        log("reuse " + destination)
        return load(destination)
    asset = unreal.EditorAssetLibrary.duplicate_asset(source, destination)
    if not asset:
        raise RuntimeError("Could not copy " + source + " to " + destination)
    unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    log("copied " + destination)
    return asset


def save_asset(asset):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_path_name())


def copy_models():
    return {
        "standardRifle": copy_asset(MODELS + "/SKM_DepotRifle", MODELS + "/SKM_standardRifle_copy"),
        "heavyRifle": copy_asset(MODELS + "/SKM_DepotRifle", MODELS + "/SKM_heavyRifle_copy"),
        "sksWood": copy_asset(MODELS + "/SKM_DepotRifle", MODELS + "/SKM_sksWood_copy"),
        "sksAdvanced": copy_asset(MODELS + "/SKM_DepotRifle", MODELS + "/SKM_sksAdvanced_copy"),
    }


def copy_stockless():
    return {
        "standardRifle": copy_asset(KIT + "/SKM_Stockless", KIT + "/SKM_standardRifle_Stockless_copy"),
        "heavyRifle": copy_asset(KIT + "/SKM_Stockless", KIT + "/SKM_heavyRifle_Stockless_copy"),
    }


def copy_sks_parts():
    wood = {
        "Action": copy_asset(KIT + "/SM_Action", KIT + "/SM_Action_sksWood_copy"),
        "Basic": copy_asset(KIT + "/SM_Basic", KIT + "/SM_Basic_sksWood_copy"),
        "Barrel": copy_asset(KIT + "/SM_Barrel", KIT + "/SM_Barrel_sksWood_copy"),
        "Butt": copy_asset(KIT + "/SM_Butt", KIT + "/SM_Butt_sksWood_copy"),
    }
    advanced = {
        "Action": copy_asset(KIT + "/SM_Action", KIT + "/SM_Action_sksAdvanced_copy"),
        "Advanced": copy_asset(KIT + "/SM_Advanced", KIT + "/SM_Advanced_sksAdvanced_copy"),
        "Barrel": copy_asset(KIT + "/SM_Barrel", KIT + "/SM_Barrel_sksAdvanced_copy"),
        "Long": copy_asset(KIT + "/SM_Long", KIT + "/SM_Long_sksAdvanced_copy"),
        "Butt": copy_asset(KIT + "/SM_Butt", KIT + "/SM_Butt_sksAdvanced_copy"),
    }
    return {"sksWood": wood, "sksAdvanced": advanced}


def copy_kits(models, stockless):
    kits = {}
    for name in ["standardRifle", "heavyRifle", "sksWood", "sksAdvanced"]:
        kits[name] = copy_asset(KIT + "/DA_Kit", KIT + "/DA_Kit_" + name + "_copy")
    for name in ["standardRifle", "heavyRifle"]:
        kit = kits[name]
        kit.set_editor_property("original", models[name])
        kit.set_editor_property("without_stock", stockless[name])
        save_asset(kit)
    return kits


def set_sks_kit_parts(kits, parts):
    source = dict(load(KIT + "/DA_Kit").get_editor_property("parts"))
    for name in ["sksWood", "sksAdvanced"]:
        kit = kits[name]
        remove = {"Advanced", "Long"} if name == "sksWood" else {"Basic"}
        current = {}
        for key, value in source.items():
            item = str(key)
            if item in remove:
                continue
            current[key] = parts[name].get(item, value)
        kit.set_editor_property("original", None)
        kit.set_editor_property("without_stock", None)
        kit.set_editor_property("parts", current)
        save_asset(kit)


def copy_loadouts(models, kits):
    loadouts = {}
    sources = {
        "standardRifle": DATA + "/DA_Infantry",
        "heavyRifle": DATA + "/DA_Heavy",
        "sksWood": DATA + "/DA_SKS",
        "sksAdvanced": DATA + "/DA_SKS",
    }
    for name, source in sources.items():
        loadout = copy_asset(source, DATA + "/DA_" + name + "_copy")
        loadout.set_editor_property("rifle", models[name])
        loadout.set_editor_property("arsenal", kits[name])
        save_asset(loadout)
        loadouts[name] = loadout
    return loadouts


def create_catalog(loadouts):
    path = DATA + "/DA_LoadoutCatalog"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        catalog = load(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.DepotLoadoutCatalog)
        catalog = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "DA_LoadoutCatalog", DATA, unreal.DepotLoadoutCatalog, factory
        )
        if not catalog:
            raise RuntimeError("Could not create DA_LoadoutCatalog")
    catalog.set_editor_property("loadouts", loadouts)
    save_asset(catalog)
    return catalog


def bind_modes(catalog):
    for path in [
        "/Game/FPS/Blueprints/BP_TeamDeathmatch",
        "/Game/FPS/Blueprints/BP_TrainingRange",
    ]:
        blueprint = load(path)
        blueprint.modify()
        cdo = blueprint.generated_class().get_default_object()
        cdo.modify()
        cdo.set_editor_property("loadout_catalog", catalog)
        if not unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False):
            raise RuntimeError("Could not save " + path)
        log("bound " + path)


models = copy_models()
stockless = copy_stockless()
sks_parts = copy_sks_parts()
kits = copy_kits(models, stockless)
set_sks_kit_parts(kits, sks_parts)
loadouts = copy_loadouts(models, kits)
catalog = create_catalog(loadouts)
bind_modes(catalog)
log("complete")
