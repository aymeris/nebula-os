// Disposition par défaut du bureau Nébula OS :
// un dock flottant centré en bas de l'écran + le fond d'écran Nébula.

var wallpaper = "file:///usr/share/wallpapers/Nebula/";

var allDesktops = desktops();
for (var i = 0; i < allDesktops.length; i++) {
    var d = allDesktops[i];
    d.wallpaperPlugin = "org.kde.image";
    d.currentConfigGroup = ["Wallpaper", "org.kde.image", "General"];
    d.writeConfig("Image", wallpaper);
    d.writeConfig("FillMode", "2");
}

var panel = new Panel;
panel.location = "bottom";
panel.height = Math.round(gridUnit * 3.2);
panel.floating = true;
panel.lengthMode = "fit";
panel.alignment = "center";
panel.hiding = "none";

// Menu des applications avec le logo Nébula
var kickoff = panel.addWidget("org.kde.plasma.kickoff");
kickoff.currentConfigGroup = ["General"];
kickoff.writeConfig("icon", "nebula-logo");
kickoff.writeConfig("favoritesPortedToKAstats", "true");
kickoff.currentConfigGroup = ["Shortcuts"];
kickoff.writeConfig("global", "Alt+F1");

panel.addWidget("org.kde.plasma.marginsseparator");

// Tâches (icônes seules) avec les applications épinglées
var tasks = panel.addWidget("org.kde.plasma.icontasks");
tasks.currentConfigGroup = ["General"];
tasks.writeConfig("launchers", [
    "applications:org.kde.dolphin.desktop",
    "applications:firefox-esr.desktop",
    "applications:nebula-store.desktop",
    "applications:org.kde.konsole.desktop",
    "applications:nebula-customize.desktop"
].join(","));
tasks.writeConfig("indicateAudioStreams", "true");
tasks.writeConfig("maxStripes", "1");

panel.addWidget("org.kde.plasma.marginsseparator");
panel.addWidget("org.kde.plasma.systemtray");

var clock = panel.addWidget("org.kde.plasma.digitalclock");
clock.currentConfigGroup = ["Appearance"];
clock.writeConfig("showDate", "true");
clock.writeConfig("dateFormat", "shortDate");

panel.addWidget("org.kde.plasma.showdesktop");
