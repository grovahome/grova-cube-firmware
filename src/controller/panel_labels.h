#pragma once

// The built-in GFX font has 21 cells in landscape and 10 in portrait.
// Caption IDs are independent of the labels, user names and wire values.
namespace panel {
struct Caption {
  const char *en, *de, *shortEn, *shortDe;
  constexpr Caption(const char* english, const char* german,
                    const char* narrowEnglish = nullptr, const char* narrowGerman = nullptr)
      : en(english), de(german), shortEn(narrowEnglish), shortDe(narrowGerman) {}
  const char* get(bool german, bool narrow) const {
    if (narrow && shortEn) return german && shortDe ? shortDe : shortEn;
    return german && de ? de : en;
  }
};

constexpr Caption Back{"Back", "Zurueck"};
constexpr Caption BackHome{"Back to Home", "Zum Start", "Back", "Zurueck"};
constexpr Caption Climate{"Climate", "Klima"};
constexpr Caption Operation{"Operation", "Betrieb"};
constexpr Caption Devices{"Devices", "Geraete"};
constexpr Caption Settings{"Settings", "Optionen"};
constexpr Caption Service{"Service", "Service"};
constexpr Caption Language{"Language", "Sprache"};
constexpr Caption IdleMode{"Idle Mode", "Ruhemodus"};
constexpr Caption Brightness{"Brightness", "Helligkeit"};
constexpr Caption Network{"Network", "Netzwerk"};
constexpr Caption IdlePages{"Idle Pages", "Ruheseiten"};
constexpr Caption OutputTest{"Output Test", "Ausgangstest", "Out Test", "Test"};
constexpr Caption Outputs{"Outputs", "Ausgaenge"};
constexpr Caption Fans{"Fans", "Luefter"};
constexpr Caption Low{"Low", "Niedrig"};
constexpr Caption Medium{"Medium", "Mittel"};
constexpr Caption High{"High", "Hoch"};
constexpr Caption ScreenOff{"Screen Off", "Display aus", "Screen Off", "Aus"};
constexpr Caption Saver{"GROVA Saver", "GROVA Logo", "GROVA", "GROVA"};
constexpr Caption AlwaysOn{"Always On", "Immer an"};
constexpr Caption Carousel{"Carousel", "Wechsel"};
constexpr Caption Waiting{"Waiting", "Warte"};
constexpr Caption ForSensor{"for sensor", "auf Sensor"};
constexpr Caption Offline{"Offline", "Offline"};
constexpr Caption Last{"Last", "Vor"};
constexpr Caption Age{"Age", "Alter"};
constexpr Caption Paused{"PAUSED", "PAUSE"};
constexpr Caption Active{"ACTIVE", "AKTIV"};
constexpr Caption SensorOffline{"Sensor offline", "Sensor offline", "Sens. off", "Sens. off"};
constexpr Caption SchedulePaused{"Schedule paused", "Plan pausiert", "Paused", "Pause"};
constexpr Caption Run{"Run", "Start"};
constexpr Caption On{"On", "An"};
constexpr Caption Off{"Off", "Aus"};
constexpr Caption WifiOn{"Wi-Fi on", "WLAN an"};
constexpr Caption Direct{"Direct AP", "Direkt-AP"};
constexpr Caption NoWifi{"No Wi-Fi", "Kein WLAN"};
constexpr Caption TurnPress{"Turn/Press", "Dreh/Klick"};
constexpr Caption PressMenu{"Press: Menu", "Klick: Menue", "Press Menu", "Menueklick"};
constexpr Caption Menu{"Menu", "Menue"};
constexpr Caption MenuHelp{"Turn/Press  Hold:Home", "Dreh/Klick Halt:Start", "Turn/Press", "Dreh/Klick"};
constexpr Caption Manual{"Manual", "Manuell"};
constexpr Caption Schedule{"Schedule", "Zeitplan"};
constexpr Caption Sensor{"Sensor", "Sensor"};
constexpr Caption Resume{"Resume", "Fortsetzen"};
constexpr Caption PauseAll{"Pause all", "Alle Pause"};
constexpr Caption BlockedAction{"Action blocked", "Gesperrt", "Blocked", "Gesperrt"};
constexpr Caption Cancel{"Cancel", "Abbruch"};
constexpr Caption AllOff{"All outputs off", "Alles aus", "All off", "Alles aus"};
constexpr Caption Enable{"Enable outputs", "Freigabe", "Enable", "Freigabe"};
constexpr Caption Confirm{"Confirm", "Bestaetige"};
constexpr Caption Review{"Review/OK", "Pruefen/OK"};
constexpr Caption NoDevices{"No devices", "Keine"};
constexpr Caption Changed{"Config changed", "Plan neu", "Changed", "Plan neu"};
constexpr Caption PressBack{"Press Back", "Zurueck"};
constexpr Caption Running{"RUNNING", "LAEUFT"};
constexpr Caption Stopped{"STOPPED", "GESTOPPT"};
constexpr Caption StopDevice{"Stop device", "Stopp", "Stop", "Stopp"};
constexpr Caption PauseToStop{"Pause all to stop", "Alle pausieren", "Pause all", "Alle Pause"};
constexpr Caption TurnStop{"Turn to stop", "Drehen zum Stoppen", "Turn: Stop", "Dreh:Stop"};
constexpr Caption StopError{"Stop error", "Stoppfeh."};
constexpr Caption PressStop{"Press Stop", "Klick:Stop"};
constexpr Caption Enabled{"ON", "AN"};
constexpr Caption Disabled{"OFF", "AUS"};
constexpr Caption Override{"Override for 15 min", "Manuell fuer 15 min", "15 min", "15 min"};
constexpr Caption Blocked{"Blocked", "Gesperrt"};
constexpr Caption PressSave{"Press Save", "Speichern"};
constexpr Caption PressAuto{"Press Auto", "Klick:Auto"};
constexpr Caption SetBack{"Turn: Set  Press:Back", "Dreh:Set Klick:Zur.", "Turn/Back", "Dreh/Zur."};
constexpr Caption SaveError{"Save error", "Fehler"};
constexpr Caption Home{"Home", "Start"};
constexpr Caption AirValues{"Air values", "Luftwerte", "Air", "Luft"};
constexpr Caption KeepPage{"Keep 1 page", "1 behalten", "Keep one", "1 behalten"};
constexpr Caption Toggle{"Press Toggle", "Umschalten", "Toggle", "Umschalten"};
constexpr Caption IdleTime{"Idle after 1 min", "Ruhe nach 1 min", "Idle 1 min", "Ruhe 1 min"};
constexpr Caption SavedStar{"Press: Save   * Saved", "Speichern * Auswahl", "Press Save", "Speichern"};
constexpr Caption StopHelp{"Turn/Press Stop", "Dreh/Klick: Stopp", "Press Stop", "Klick:Stop"};
constexpr Caption Assigned{"Assigned", "Belegt"};
constexpr Caption Unassign{"Unassign in web UI", "Im Web entfernen", "Use web UI", "Web nutzen"};
constexpr Caption HoldHome{"Hold: Home", "Halt:Start", "Hold Home", "Halt:Start"};
constexpr Caption Unavailable{"Test unavailable", "Test gesperrt", "Locked", "Gesperrt"};
constexpr Caption PauseCore{"Pause via Operation", "Betrieb: Pause", "Pause Core", "Pausieren"};
constexpr Caption TestError{"Test error", "Testfehler"};
constexpr Caption SetLevel{"Turn to set level", "Drehen fuer Wert", "Turn level", "Dreh:Wert"};
constexpr Caption PressRun{"Press Run", "Klick:Los"};
constexpr Caption LeafEstimate{"Leaf VPD*", "Blatt-VPD*"};
constexpr Caption Leaf{"Leaf VPD", "Blatt-VPD"};
constexpr Caption Margin{"Dew margin", "Tauabstand"};
constexpr Caption Estimate{"*Estimate", "*Geschaetzt", "*Estimate", "*Schaetz."};
constexpr Caption Vapor{"Vapor", "Dampf"};
constexpr Caption Saturation{"Sat vapor", "Saettigung"};
constexpr Caption PageHelp{"Turn: Page Press:Back", "Dreh:Seite Klick:Zur.", "Turn/Back", "Dreh/Zur."};
constexpr Caption Calculated{"Calculated climate", "Klimawerte", "Calculated", "Berechnet"};
constexpr Caption AirVpd{"Air VPD", "Luft-VPD"};
constexpr Caption DewPoint{"Dew point", "Taupunkt"};
constexpr Caption Absolute{"Abs humid.", "Abs.Feuch."};
constexpr Caption WetBulb{"Wet bulb", "Feuchtk.", "Wet bulb*", "Feuchtk.*"};
constexpr Caption Estimated{" est", " ca."};
constexpr Caption Setup{"GROVA Wi-Fi Setup", "GROVA WLAN Setup", "Wi-Fi", "WLAN"};
constexpr Caption Temp{"Temp", "Temp"};
constexpr Caption Humidity{"Humidity", "Feuchte"};
constexpr Caption Pressure{"Pressure", "Druck"};
constexpr Caption Temperature{"Temperature", "Temperatur", "Temp", "Temp"};
constexpr Caption Setpoints{"Setpoints", "Sollwerte"};
constexpr Caption Connected{"Wi-Fi connected", "WLAN verbunden", "Wi-Fi OK", "WLAN OK"};
constexpr Caption Browser{"Open in browser", "Im Browser oeffnen", "Web IP", "Web-IP"};
constexpr Caption BackHelp{"Press: Back Hold:Home", "Klick:Zur. Halt:Start", "Press Back", "Zurueck"};
constexpr Caption Warning{"Warning", "Warnung"};
constexpr Caption CheckSystem{"Check System", "System pruefen", "See System", "System"};
}  // namespace panel
