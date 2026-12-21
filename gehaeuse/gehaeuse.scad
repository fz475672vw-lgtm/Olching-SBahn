// Gehäuse für S-Bahn-Anzeige: ESP32-DevKit (30 Pin) + 1,8"-TFT (ST7735, rote Platine)
// Zweiteilig: "front" (Fenster fürs Display) und "back" (Rückteil mit USB-Öffnung).
// Verschraubt mit 4 Blechschrauben 2,2 x ca. 25 mm (von hinten durch das Rückteil
// bis in die Dome des Frontteils).
//
// WICHTIG: Alle Maße unten sind Schätzwerte (Standard-Module). Bitte mit einer
// Schieblehre nachmessen, bevor du druckst, und die Werte anpassen!
//
// STL erzeugen:  openscad -o front.stl -D 'part="front"' gehaeuse.scad
//                openscad -o back.stl  -D 'part="back"'  gehaeuse.scad
// Oder in OpenSCAD öffnen (part="both" zeigt beide Teile nebeneinander) -> F6 -> STL exportieren.

part = "both";          // "front", "back" oder "both"

// ---- Display-Modul (Platine) ----
pcb_w = 58.0;           // Länge der Display-Platine (quer eingebaut), gemessen
pcb_h = 34.0;           // Breite der Display-Platine, gemessen
pcb_clear = 0.4;        // Spiel rundum
// Gemessen: sichtbares Glas ca. 45 x 35 mm (inkl. schwarzem Rand), Bild darin ca. 35 x 28 mm.
// Das Fenster hat genau dieses Maß. Das Glas liegt dann ohne Spiel im Fenster; passt es beim
// Probedruck nicht, hier 0,3-0,5 mm zugeben. Die Platine (58 mm lang) wird von der Frontplatte gehalten.
win_w = 45.0;           // Fensterbreite (Querformat, lange Seite)
win_h = 35.0;           // Fensterhöhe
win_dx = 0;             // Fenster verschieben (mm), falls das Glas nicht mittig sitzt
win_dy = 0;
pocket_d = 4.5;         // Tiefe der Aufnahme für die Platine (Glas + Platine)

// ---- ESP32-Board ----
esp_w = 52.0;           // Länge des ESP32-Boards
esp_h = 28.0;           // Breite (gemessen: 52 x 28 mm)
usb_w = 12.0;           // USB-Öffnung (Breite)
usb_h = 6.5;            // USB-Öffnung (Höhe)

// ---- Gehäuse ----
wall = 2.4;
front_plate = 2.0;      // Dicke der Frontplatte vor der Platine
front_depth = 16;       // Innentiefe Frontteil (Platine + Kabel/Stecker)
back_depth = 14;        // Innentiefe Rückteil (ESP32)
margin = 5.0;           // Platz neben der Platine (für Schraubdome)
boss_d = 5.0;           // Durchmesser der Schraubdome
pilot_d = 1.9;          // Kernloch im Frontteil für 2,2-mm-Blechschraube
screw_hole = 2.6;       // Durchgangsloch im Rückteil
$fn = 48;

cav_w = pcb_w + 2*margin;
cav_h = pcb_h + 2*margin;
out_w = cav_w + 2*wall;
out_h = cav_h + 2*wall;
boss_in = boss_d/2 - 0.4;   // Mittelpunkt der Dome von der Hohlraum-Ecke (ragt leicht in die Wand)

module rbox(w, h, d, r=2) {
  hull() for (x=[-1,1], y=[-1,1])
    translate([x*(w/2-r), y*(h/2-r), 0]) cylinder(r=r, h=d);
}

module corners() {
  for (x=[-1,1], y=[-1,1])
    translate([x*(cav_w/2-boss_in), y*(cav_h/2-boss_in), 0]) children();
}

module front() {
  difference() {
    union() {
      difference() {
        rbox(out_w, out_h, front_plate + front_depth);
        // Hohlraum
        translate([0,0,front_plate]) rbox(cav_w, cav_h, front_depth+1, 1);
      }
      // Schraubdome
      corners() translate([0,0,front_plate]) cylinder(d=boss_d, h=front_depth);
    }
    // Sichtfenster
    translate([win_dx, win_dy, -1]) translate([-win_w/2, -win_h/2, 0]) cube([win_w, win_h, front_plate+2]);
    // Aufnahme der Platine (von innen eingelassen)
    translate([-(pcb_w+2*pcb_clear)/2, -(pcb_h+2*pcb_clear)/2, front_plate])
      cube([pcb_w+2*pcb_clear, pcb_h+2*pcb_clear, pocket_d]);
    // Kernlöcher
    corners() translate([0,0,front_plate+front_depth-9]) cylinder(d=pilot_d, h=10);
  }
}

module back() {
  ew = esp_w + 0.8;   // Spiel für das Board
  eh = esp_h + 0.8;
  difference() {
    union() {
      difference() {
        rbox(out_w, out_h, wall + back_depth);
        translate([0,0,wall]) rbox(cav_w, cav_h, back_depth+1, 1);
      }
      // Schraubdome (führen die langen Schrauben bis ins Frontteil)
      corners() translate([0,0,wall-0.1]) cylinder(d=boss_d, h=back_depth+0.1);
      // Auflageschienen für das ESP32-Board (Platine liegt auf 4 mm hohen Schienen)
      for (y=[-1,1])
        translate([-ew/2, y*(eh/2-1.5) - 1.5, wall - 0.1]) cube([ew, 3, 4.1]);
      // Anschläge, damit das Board nicht rutscht
      for (x=[-1,1], y=[-1,1])
        translate([x*(ew/2+0.8) - 0.8 - x*0.3, y*(eh/2+0.8) - 0.8 - y*0.3, wall - 0.1]) cube([1.6, 1.6, 7.1]);
    }
    // USB-Öffnung an der linken Schmalseite (Board-USB zeigt nach links)
    translate([-out_w/2-1, -usb_w/2, wall+4+1.6-1.5]) cube([wall+margin+2, usb_w, usb_h]);
    // Schraublöcher
    corners() translate([0,0,-1]) cylinder(d=screw_hole, h=wall+back_depth+2);
    corners() translate([0,0,-0.01]) cylinder(d1=4.6, d2=screw_hole, h=1.4); // Senkung
    // Entlüftung (Schlitze)
    for (i=[-2:2]) translate([i*6 - 1, -out_h/4, -1]) cube([2, out_h/2, wall+2]);
  }
}

if (part == "front") front();
else if (part == "back") back();
else {
  front();
  translate([out_w + 10, 0, 0]) back();
}
