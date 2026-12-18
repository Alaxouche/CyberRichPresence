module CyberRichPresence

public class CyberRichPresenceSystem extends ScriptableSystem {
  private let m_tick: DelayID;

  private let m_ticking: Bool;

  private func OnAttach() -> Void {
    CRP_SetFlag("pause_menu", false);
    CRP_SetFlag("death_menu", false);
    CRP_SetFlag("map_menu", false);
    CRP_SetFlag("hub_menu", false);
    CRP_SetFlag("photo_mode", false);
    this.Schedule(1.0);
  }

  private func OnDetach() -> Void {
    if this.m_ticking {
      GameInstance.GetDelaySystem(this.GetGameInstance()).CancelCallback(this.m_tick);
      this.m_ticking = false;
    };
    CRP_Clear();
    CRP_Commit();
  }

  public final func Schedule(delay: Float) -> Void {
    let callback: ref<CyberRichPresenceTick> = new CyberRichPresenceTick();
    callback.system = this;
    this.m_tick = GameInstance.GetDelaySystem(this.GetGameInstance()).DelayCallback(callback, delay, false);
    this.m_ticking = true;
  }

  public final func Tick() -> Void {
    this.m_ticking = false;
    this.Collect();
    this.Schedule(1.0);
  }

  private final func Collect() -> Void {
    let game: GameInstance = this.GetGameInstance();
    let player: ref<PlayerPuppet> = GetPlayer(game);
    CRP_Clear();
    if !IsDefined(player) {
      CRP_Commit();
      return;
    };

    if !GameInstance.GetPhotoModeSystem(game).IsPhotoModeActive() {
      CRP_SetFlag("photo_mode", false);
    };
    CRP_Set("in_game", "1");
    this.CollectCharacter(game, player);
    this.CollectDistrict(game);
    this.CollectQuest(game);
    this.CollectVehicleAndRadio(game, player);
    this.CollectCombat(player);
    this.CollectTime(game);
    CRP_Commit();
  }

  private final func CollectCharacter(game: GameInstance, player: ref<PlayerPuppet>) -> Void {
    let statsId: StatsObjectID = Cast<StatsObjectID>(player.GetEntityID());
    let stats: ref<StatsSystem> = GameInstance.GetStatsSystem(game);
    CRP_Set("level", IntToString(RoundF(stats.GetStatValue(statsId, gamedataStatType.Level))));
    CRP_Set("street_cred", IntToString(RoundF(stats.GetStatValue(statsId, gamedataStatType.StreetCred))));
    CRP_Set("max_health", IntToString(RoundF(stats.GetStatValue(statsId, gamedataStatType.Health))));
    CRP_Set("armor", IntToString(RoundF(stats.GetStatValue(statsId, gamedataStatType.Armor))));
    let health: Float = GameInstance.GetStatPoolsSystem(game).GetStatPoolValue(statsId, gamedataStatPoolType.Health, false);
    CRP_Set("health", IntToString(RoundF(health)));
    CRP_Set("eddies", IntToString(GameInstance.GetTransactionSystem(game).GetItemQuantity(player, MarketSystem.Money())));
    CRP_Set("gender_id", StrLower(NameToString(player.GetResolvedGenderName())));

    let dev: ref<PlayerDevelopmentSystem> = GameInstance.GetScriptableSystemsContainer(game).Get(n"PlayerDevelopmentSystem") as PlayerDevelopmentSystem;
    if IsDefined(dev) {
      switch dev.GetLifePath(player) {
        case gamedataLifePath.Nomad:
          CRP_Set("lifepath_id", "nomad");
          this.SetLifePathName(t"LifePaths.Nomad");
          break;
        case gamedataLifePath.StreetKid:
          CRP_Set("lifepath_id", "streetkid");
          this.SetLifePathName(t"LifePaths.StreetKid");
          break;
        case gamedataLifePath.Corporate:
          CRP_Set("lifepath_id", "corporate");
          this.SetLifePathName(t"LifePaths.Corporate");
          break;
        default:
          break;
      };
    };

    if player.IsDead() {
      CRP_Set("dead", "1");
    };
  }

  private final func SetLifePathName(id: TweakDBID) -> Void {
    let record: ref<LifePath_Record> = TweakDBInterface.GetLifePathRecord(id);
    if IsDefined(record) {
      CRP_Set("lifepath", GetLocalizedTextByKey(record.DisplayName()));
    };
  }

  private final func CollectDistrict(game: GameInstance) -> Void {
    let prevention: ref<PreventionSystem> = GameInstance.GetScriptableSystemsContainer(game).Get(n"PreventionSystem") as PreventionSystem;
    if !IsDefined(prevention) {
      return;
    };
    let district: wref<District> = prevention.GetCurrentDistrict();
    if !IsDefined(district) {
      return;
    };
    let record: ref<District_Record> = district.GetDistrictRecord();
    if !IsDefined(record) {
      return;
    };
    let parent: wref<District_Record> = record.ParentDistrict();
    if IsDefined(parent) {
      CRP_Set("district", GetLocalizedText(parent.LocalizedName()));
      CRP_Set("district_id", StrLower(parent.EnumName()));
      CRP_Set("subdistrict", GetLocalizedText(record.LocalizedName()));
      CRP_Set("subdistrict_id", StrLower(record.EnumName()));
    } else {
      CRP_Set("district", GetLocalizedText(record.LocalizedName()));
      CRP_Set("district_id", StrLower(record.EnumName()));
    };
  }

  private final func CollectQuest(game: GameInstance) -> Void {
    let journal: ref<JournalManager> = GameInstance.GetJournalManager(game);
    let tracked: wref<JournalEntry> = journal.GetTrackedEntry();
    let objective: wref<JournalQuestObjectiveBase> = tracked as JournalQuestObjectiveBase;
    if !IsDefined(objective) {
      return;
    };
    CRP_Set("objective", GetLocalizedText(objective.GetDescription()));
    let phase: wref<JournalEntry> = journal.GetParentEntry(tracked);
    if !IsDefined(phase) {
      return;
    };
    let quest: wref<JournalQuest> = journal.GetParentEntry(phase) as JournalQuest;
    if !IsDefined(quest) {
      return;
    };
    CRP_Set("quest", GetLocalizedText(quest.GetTitle(journal)));
    CRP_Set("quest_type_id", StrLower(EnumValueToString("gameJournalQuestType", Cast<Int64>(EnumInt(quest.GetType())))));
  }

  private final func CollectVehicleAndRadio(game: GameInstance, player: ref<PlayerPuppet>) -> Void {
    let radioDone: Bool = false;
    let vehicle: wref<VehicleObject> = GetMountedVehicle(player);
    if IsDefined(vehicle) {
      CRP_Set("in_vehicle", "1");
      CRP_Set("vehicle", GetLocalizedTextByKey(vehicle.GetRecord().DisplayName()));
      if IsDefined(vehicle as BikeObject) {
        CRP_Set("vehicle_kind", "bike");
      } else {
        if IsDefined(vehicle as AVObject) {
          CRP_Set("vehicle_kind", "av");
        } else {
          CRP_Set("vehicle_kind", "car");
        };
      };
      if vehicle.IsPlayerDriver() {
        CRP_Set("driving", "1");
      };
      let raw: Float = vehicle.GetCurrentSpeed();
      let absSpeed: Float = AbsF(raw);
      let mph: Float = absSpeed * GameInstance.GetStatsDataSystem(game).GetValueFromCurve(n"vehicle_ui", absSpeed, n"speed_to_multiplier");
      CRP_Set("speed_mph", IntToString(RoundF(mph)));
      CRP_Set("speed_kmh", IntToString(RoundF(mph * 1.609344)));
      if mph >= 1.0 {
        CRP_Set("moving", "1");
        if raw < 0.0 {
          CRP_Set("reversing", "1");
        };
      };
      if vehicle.IsRadioReceiverActive() {
        let vTrack: String = GetLocalizedTextByKey(vehicle.GetRadioReceiverTrackName());
        CRP_Set("radio", "1");
        CRP_Set("radio_station", GetLocalizedTextByKey(vehicle.GetRadioReceiverStationName()));
        CRP_Set("radio_song", vTrack);
        radioDone = true;
      };
    };

    if !radioDone {
      let pocket: ref<PocketRadio> = player.GetPocketRadio();
      if IsDefined(pocket) && pocket.IsActive() {
        CRP_Set("radio", "1");
        CRP_Set("pocket_radio", "1");
        CRP_Set("radio_station", GetLocalizedTextByKey(pocket.GetStationName()));
        CRP_Set("radio_song", GetLocalizedTextByKey(pocket.GetTrackName()));
      };
    };
  }

  private final func CollectCombat(player: ref<PlayerPuppet>) -> Void {
    if player.IsInCombat() {
      CRP_Set("in_combat", "1");
    };
    let weapon: ref<WeaponObject> = GameObject.GetActiveWeapon(player);
    if IsDefined(weapon) {
      let record: ref<WeaponItem_Record> = weapon.GetWeaponRecord();
      if IsDefined(record) {
        CRP_Set("weapon", GetLocalizedTextByKey(record.DisplayName()));
      };
    };
  }

  private final func CollectTime(game: GameInstance) -> Void {
    let time: GameTime = GameInstance.GetTimeSystem(game).GetGameTime();
    let hours: Int32 = GameTime.Hours(time);
    let minutes: Int32 = GameTime.Minutes(time);
    let hh: String = hours < 10 ? "0" + IntToString(hours) : IntToString(hours);
    let mm: String = minutes < 10 ? "0" + IntToString(minutes) : IntToString(minutes);
    CRP_Set("time", hh + ":" + mm);
    if hours >= 20 || hours < 6 {
      CRP_Set("night", "1");
    };
  }
}

public class CyberRichPresenceTick extends DelayCallback {
  public let system: wref<CyberRichPresenceSystem>;

  public func Call() -> Void {
    if IsDefined(this.system) {
      this.system.Tick();
    };
  }
}
