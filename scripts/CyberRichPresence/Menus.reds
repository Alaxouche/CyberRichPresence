module CyberRichPresence.Menus

@wrapMethod(SingleplayerMenuGameController)
protected cb func OnInitialize() -> Bool {
  let result: Bool = wrappedMethod();
  CRP_SetFlag("main_menu", true);
  return result;
}

@wrapMethod(SingleplayerMenuGameController)
protected cb func OnUninitialize() -> Bool {
  CRP_SetFlag("main_menu", false);
  return wrappedMethod();
}

@wrapMethod(PauseMenuGameController)
protected cb func OnInitialize() -> Bool {
  let result: Bool = wrappedMethod();
  CRP_SetFlag("pause_menu", true);
  return result;
}

@wrapMethod(PauseMenuGameController)
protected cb func OnUninitialize() -> Bool {
  CRP_SetFlag("pause_menu", false);
  return wrappedMethod();
}

@wrapMethod(DeathMenuGameController)
protected cb func OnInitialize() -> Bool {
  let result: Bool = wrappedMethod();
  CRP_SetFlag("death_menu", true);
  return result;
}

@wrapMethod(DeathMenuGameController)
protected cb func OnUninitialize() -> Bool {
  CRP_SetFlag("death_menu", false);
  return wrappedMethod();
}

@wrapMethod(WorldMapMenuGameController)
protected cb func OnInitialize() -> Bool {
  let result: Bool = wrappedMethod();
  CRP_SetFlag("map_menu", true);
  return result;
}

@wrapMethod(WorldMapMenuGameController)
protected cb func OnUninitialize() -> Bool {
  CRP_SetFlag("map_menu", false);
  return wrappedMethod();
}

@wrapMethod(MenuHubGameController)
protected cb func OnInitialize() -> Bool {
  let result: Bool = wrappedMethod();
  CRP_SetFlag("hub_menu", true);
  return result;
}

@wrapMethod(MenuHubGameController)
protected cb func OnUninitialize() -> Bool {
  CRP_SetFlag("hub_menu", false);
  return wrappedMethod();
}

@wrapMethod(gameuiPhotoModeMenuController)
protected cb func OnShow(reversedUI: Bool) -> Bool {
  let result: Bool = wrappedMethod(reversedUI);
  CRP_SetFlag("photo_mode", true);
  return result;
}

@wrapMethod(gameuiPhotoModeMenuController)
protected cb func OnHide() -> Bool {
  CRP_SetFlag("photo_mode", false);
  return wrappedMethod();
}

@wrapMethod(gameuiPhotoModeMenuController)
protected cb func OnUninitialize() -> Bool {
  CRP_SetFlag("photo_mode", false);
  return wrappedMethod();
}
