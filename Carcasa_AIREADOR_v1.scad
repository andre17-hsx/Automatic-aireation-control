// =====================================================================
// CARCASA — Control Automatizado de Aireador Mecánico (INGELTRON S.A.)
// Generado a partir de las medidas reales del PCB:
//   AIREADOR MECANICO 1.1 / mechanical_aereator_SMD.kicad_pcb
// Unidades: milímetros. Programa: OpenSCAD (openscad.org)
// =====================================================================
$fn = 64;

// ---------------------------------------------------------------------
// 1. DATOS DEL PCB (tomados de Edge.Cuts y del taladro NPTH ⌀2.9mm)
// ---------------------------------------------------------------------
pcb_L = 135.325;   // largo del PCB (eje X)
pcb_W = 86.175;    // ancho del PCB (eje Y)
pcb_T = 1.6;       // espesor del PCB

// Orificios de montaje ⌀2.9mm, coordenadas locales al PCB
// (origen en la esquina inferior-izquierda del PCB, X→derecha, Y→arriba).
// [ACTUALIZADO] El mechanical_aereator_SMD-NPTH.drl que se usó originalmente
// (2026-07-07) quedó desactualizado tras una edición posterior del PCB
// (2026-07-20): el punto de apoyo central se movió. Recalculado ahora
// directamente desde los footprints "np_thru_hole" del .kicad_pcb vigente,
// restando el origen del contorno Edge.Cuts (13.175, 40.675) e invirtiendo
// el eje Y — mismo criterio de siempre, solo que sobre datos frescos.
mount_holes = [
    [3.475,   82.450],  // esquina superior-izquierda
    [3.825,    4.000],  // esquina inferior-izquierda
    [66.861,  62.575],  // punto de apoyo central (movido ~2.8mm respecto a la v. anterior)
    [131.250,  3.900],  // esquina inferior-derecha
    [131.586, 82.625],  // esquina superior-derecha
];
hole_d = 2.9;

// ---------------------------------------------------------------------
// 1b. DATOS DEL MÓDULO HELTEC WiFi LoRa 32 V3 (de la hoja de datos)
// ---------------------------------------------------------------------
// El Heltec NO va soldado a este PCB (se conecta por headers/borneras),
// así que necesita su propio soporte + ventana en la tapa, alineados
// entre sí. No tiene agujeros de montaje: se sujeta por los bordes.
heltec_L    = 50.2;   // largo de la placa (eje X, según hoja de datos)
heltec_W    = 25.5;   // ancho de la placa (eje Y)
heltec_pin_span = 2.54 * 17; // envolvente de las dos filas de pines (43.18mm)

// Vidrio/bisel de la pantalla: ancho tomado de la hoja de datos (33.28mm).
// Alto NO está acotado en la hoja compartida — ESTIMADO a partir de una
// proporción 128:64 típica de este display. VERIFICAR con calibre antes
// de imprimir la pieza final.
heltec_bezel_w  = 33.28;
heltec_bezel_h  = 20.5;   // ESTIMADO — confirmar con la unidad física

// POSICIÓN REAL del Heltec sobre el PCB (NO centrada — está corrida hacia
// la izquierda). Calculada a partir de los DOS zócalos de 18 pines donde
// se enchufa el módulo ("J6"/"J9" en mechanical_aereator_SMD.kicad_pcb,
// footprint PinSocket_1x18_P2.54mm_Vertical), no asumida:
//   J6: at (27.38, 53.95) rot 90°  →  fila de pines en X global [27.38, 70.56]
//   J9: at (27.38, 77.00) rot 90°  →  misma fila en X, Y global 77.00
// Convertido a coordenadas locales del PCB (mismo criterio que mount_holes:
// origen en la esquina inferior-izquierda, restando (13.175, 40.675) del
// Edge.Cuts e invirtiendo Y):
//   X local: [14.205, 57.385]  (centro 35.795 — el 26% del largo del PCB,
//                                bastante a la izquierda del centro 67.66)
//   Y local: [49.850, 72.900]  (centro 61.375)
// El bisel de la pantalla se asume centrado en el propio módulo Heltec
// (no acotado en la hoja de datos); si al probar la ventana queda corrida
// respecto al vidrio real, ajusta heltec_offset_x/y.
heltec_pcb_x = 35.795;
heltec_pcb_y = 61.375;
heltec_offset_x = 0; // ajuste fino manual (mm) si el bisel no está centrado
heltec_offset_y = 0;

// ---------------------------------------------------------------------
// 1c. SALIDA DE ANTENA — por la PARED SUPERIOR de la base
// ---------------------------------------------------------------------
// ORIENTACIÓN DE MONTAJE (clave): la caja va COLGADA EN UNA PARED, con la
// TAPA mirando al FRENTE (hacia el operador). Es decir:
//   - la tapa es una cara VERTICAL → un agujero en la tapa apunta
//     horizontal (error de la versión anterior);
//   - la pared del lado +Y (la de arriba en el plano del PCB) queda
//     mirando AL CIELO → un agujero que la atraviesa tiene el eje
//     VERTICAL. Ahí va el bulkhead SMA, y la antena enroscada por fuera
//     queda de pie, como en la foto de referencia (caja blanca).
// Los prensaestopas ya están en la pared opuesta (lado Y=0), que colgada
// queda mirando al piso: los cables salen por abajo y la antena por
// arriba, sin cruzarse.
antenna_conn_d = 9.5;   // pasante para el bulkhead SMA (rosca 3/8-32 UNEF)
antenna_boss_d = 20;    // refuerzo alrededor del agujero, por DENTRO de la
                         // pared (la cara exterior queda plana para asentar
                         // la tuerca/arandela del conector)
antenna_boss_h = 1.5;   // espesor extra del refuerzo. Apriete total =
                         // wall + antenna_boss_h. Debe ser MENOR que el
                         // largo de rosca del conector (típico 8-10mm).
antenna_inset  = 20;    // distancia del eje del conector al borde derecho
                         // de la carcasa (medida en X)
// Profundidad del eje respecto a la cara de la tapa: se calcula en la
// sección 3 para dejar la tuerca interior con espacio libre bajo la tapa.

// ---------------------------------------------------------------------
// 2. PARÁMETROS DE LA CARCASA — AJUSTABLES
// ---------------------------------------------------------------------
wall        = 2.5;   // espesor de pared
margin      = 9.0;   // holgura entre el borde del PCB y la pared interior
                      // (debe ser >= diámetro del poste de esquina de la tapa,
                      // para que ambos postes no se toquen — ver corner_inset)
corner_r    = 6.5;   // radio de esquina exterior (silueta más suave)

// --- Estética: bisel cosmético en el canto superior de la BASE (no toca
// el sellado) ---
base_chamfer_h = 2.0; // alto del bisel en la base (debe ser << lid_skirt_h)
base_chamfer_w = 1.0; // profundidad horizontal (debe ser < wall, deja pared sana)

// --- Estética: TAPA tipo "domo/pastilla" (tipo cápsula redondeada) ---
// Reemplaza la tapa plana con bisel por una carcasa alta con las esquinas
// y bordes totalmente redondeados (radio dome_r en todo el contorno,
// no solo en planta), con una meseta plana arriba donde van la ventana,
// los botones y el panel — igual que antes, solo que ahora ese plano
// queda "hundido" dentro de una cúpula en vez de ser toda la tapa.
dome_r    = 10.0; // radio de redondeo del domo (esquinas Y bordes)
dome_wall = wall; // espesor de pared del domo (mismo que el resto)

floor_t     = 2.5;   // espesor del piso de la base
standoff_h  = 6.0;   // altura de los postes bajo el PCB (espacio para soldaduras)
above_clear = 26.0;  // espacio libre sobre el PCB (módulo de relés, fusible, etc.)
                      // AJUSTAR según la altura real del componente más alto.

boss_od     = 6.5;   // diámetro exterior de los postes de montaje del PCB
pilot_d     = 2.5;   // piloto para tornillo autorroscante M3

corner_boss_od = 8.0;  // postes de esquina para cerrar la tapa
corner_boss_pilot = 2.5;
corner_inset   = 7.0;  // distancia de los postes de esquina a las paredes
                        // (debe quedar en la franja "margin", fuera de la
                        // huella del PCB, para no chocar contra los postes
                        // de montaje del PCB — franja disponible = margin)

lid_t       = 18.0;  // altura total del domo de la tapa (antes era el espesor
                      // de una tapa plana; ahora es la altura de la cápsula,
                      // desde su base plana hasta el punto más alto)
lid_skirt_h = 6.0;   // faldón que entra en la base (sella contra polvo/salpicaduras)
fit_clear   = 0.35;  // holgura de ajuste faldón/cavidad

// Ranura frontal abierta (pared Y=0) — reemplaza los prensaestopas
// individuales por una sola abertura ancha que deja el conector/bornera
// del PCB a la vista, como en la referencia. IMPORTANTE: esto elimina el
// sellado contra polvo/salpicaduras en esa pared (antes los prensaestopas
// sellaban cada cable). Si necesitas ese sellado, vuelve a la versión con
// gland_holes().
notch_margin = 14;  // separación del borde de la ranura a las esquinas
                     // (debe dejar libres los postes de esquina)
notch_z1     = floor_t + 2; // pequeño labio de piso que queda cerrado, por
                             // resistencia mecánica de la pared
notch_r      = 8;   // radio de las esquinas de la ranura

// Bandeja del Heltec (colgada del interior de la tapa, en su posición real
// — ver heltec_pcb_x/y arriba) y botones START/STOP.
heltec_fit_clear = 0.6;  // holgura del bolsillo alrededor de la placa
tray_wall_h      = 4.0;  // alto de las paredes de la bandeja (clip de borde)
tray_lip         = 1.3;  // saliente de la lengüeta que retiene la placa

window_margin = 1.0; // la ventana se corta un poco más grande que el bisel
button_d    = 16;    // pulsadores de panel START/STOP (tipo referencia)
button_gap  = 30;
button_y_from_top  = 62; // los botones quedan fijos; solo la ventana OLED
                          // se movió a la posición real del Heltec

// ---------------------------------------------------------------------
// 3. DIMENSIONES DERIVADAS
// ---------------------------------------------------------------------
inner_L = pcb_L + 2*margin;
inner_W = pcb_W + 2*margin;
outer_L = inner_L + 2*wall;
outer_W = inner_W + 2*wall;
base_h  = floor_t + standoff_h + pcb_T + above_clear;

// Centro de la bandeja del Heltec sobre la tapa — en la MISMA posición
// (X,Y) que ocupa el módulo real sobre el PCB dentro de la caja, para que
// la ventana quede exactamente encima de la pantalla física.
heltec_cx = wall + margin + heltec_pcb_x + heltec_offset_x;
heltec_cy = wall + margin + heltec_pcb_y + heltec_offset_y;

// Posición del conector de antena en la pared superior (+Y) de la base:
// X cerca de la esquina derecha (lejos del poste de esquina), Z a media
// altura de la zona de componentes para que la tuerca interior no choque
// ni con el PCB ni con el faldón de la tapa (que baja lid_skirt_h).
antenna_x = outer_L - antenna_inset;
antenna_z = floor_t + standoff_h + pcb_T + above_clear/2;

// Panel hundido (cosmético) que enmarca la ventana OLED y los botones,
// como una "placa de control". Puramente decorativo — no reemplaza a la
// ventana ni a los agujeros de botón, que se siguen recortando por su
// cuenta encima de este panel.
panel_top    = heltec_cy + heltec_W/2 + heltec_fit_clear + 3;
panel_bottom = (outer_W - button_y_from_top) - button_d/2 - 4;
panel_h      = panel_top - panel_bottom;
panel_w      = max(heltec_L + 2*heltec_fit_clear, button_gap + button_d) + 12;
panel_cy     = (panel_top + panel_bottom) / 2;
panel_depth  = 0.6;
panel_r      = 5;

echo("Carcasa exterior (L x W x H base): ", outer_L, outer_W, base_h);

// ---------------------------------------------------------------------
// 4. PRIMITIVA: rectángulo con esquinas redondeadas
// ---------------------------------------------------------------------
module rounded_rect(l, w, r) {
    hull() {
        for (x = [r, l - r], y = [r, w - r])
            translate([x, y]) circle(r = r);
    }
}

// Prisma con bisel cosmético solo en el canto SUPERIOR (la base, en z=0,
// queda intacta — es la superficie que sella/asienta). El bisel es una
// franja de altura `ch` que va de la silueta completa a una silueta
// achicada `cw` en cada borde, así que nunca reduce el espesor de pared
// disponible por debajo de (wall - cw).
module chamfered_prism(l, w, r, h, ch, cw) {
    union() {
        linear_extrude(height = h - ch)
            rounded_rect(l, w, r);
        translate([0, 0, h - ch])
            hull() {
                linear_extrude(height = 0.01)
                    rounded_rect(l, w, r);
                translate([cw, cw, ch - 0.01])
                    linear_extrude(height = 0.01)
                        rounded_rect(l - 2*cw, w - 2*cw, max(r - cw, 0.3));
            }
    }
}

// Sólido tipo "cápsula/pastilla": prisma rectangular con esquinas y bordes
// redondeados en 3D (no solo en planta) por un radio `r` constante, con
// una meseta plana arriba (a altura total `h`) donde se recortan la
// ventana/botones, y base plana en z=0 para asentar sobre el faldón.
// Técnica: minkowski de un prisma (más chico) con una esfera de radio r —
// el resultado tiene lados/esquinas redondeados con ese mismo radio en
// toda la altura, más un casquete esférico arriba, truncado en z=0.
module pillow_solid(l, w, h, r) {
    intersection() {
        minkowski() {
            translate([r, r, 0])
                linear_extrude(height = max(h - r, 0.01))
                    square([max(l - 2*r, 0.1), max(w - 2*r, 0.1)]);
            sphere(r = r, $fn = 40);
        }
        translate([-1, -1, -1])
            cube([l + 2, w + 2, h + r + 2]);
    }
}

// ---------------------------------------------------------------------
// 5. BASE — cubeta con paredes, piso, postes de PCB y postes de tapa
// ---------------------------------------------------------------------
module base_shell() {
    difference() {
        chamfered_prism(outer_L, outer_W, corner_r, base_h,
                         base_chamfer_h, base_chamfer_w);
        translate([wall, wall, floor_t])
            linear_extrude(height = base_h)
                rounded_rect(inner_L, inner_W, max(corner_r - wall, 0.1));
    }
}

module pcb_standoffs() {
    for (p = mount_holes) {
        translate([wall + margin + p[0], wall + margin + p[1], floor_t]) {
            difference() {
                cylinder(d = boss_od, h = standoff_h);
                translate([0, 0, standoff_h - 4.5])
                    cylinder(d = pilot_d, h = 5);
            }
        }
    }
}

module corner_bosses() {
    positions = [
        [corner_inset, corner_inset],
        [outer_L - corner_inset, corner_inset],
        [corner_inset, outer_W - corner_inset],
        [outer_L - corner_inset, outer_W - corner_inset],
    ];
    for (p = positions) {
        translate([p[0], p[1], 0]) {
            difference() {
                cylinder(d = corner_boss_od, h = base_h);
                translate([0, 0, base_h - 10])
                    cylinder(d = corner_boss_pilot, h = 11);
            }
        }
    }
}

// -----------------------------------------------------------------
// RANURA FRONTAL — pared Y=0, abierta de lado a lado (no es un agujero
// pasante como los prensaestopas: se quita toda la pared en esa franja,
// dejando el conector/bornera del PCB directamente accesible). Deja un
// pequeño labio de piso (notch_z1) por resistencia y un margen a cada
// lado (notch_margin) para no comerse los postes de esquina.
// -----------------------------------------------------------------
module front_notch() {
    // [FIX] La versión anterior usaba rotate([-90,0,0]), que invierte el
    // eje Z de la ranura: en vez de crecer hacia ARRIBA desde notch_z1,
    // crecía hacia ABAJO (quedando casi toda por debajo del piso, fuera
    // de la pared real) y solo dejaba visible una rendija de ~3mm justo
    // encima de notch_z1 — el "hueco" de 3.5mm que se veía. Con
    // rotate([90,0,0]) (sin el signo negativo) y el offset en Y corregido
    // para acompañar el giro, la ranura ahora sí crece hacia arriba,
    // desde notch_z1 hasta el borde superior de la pared.
    nx = outer_L - 2*notch_margin;
    nz = base_h - notch_z1 + 1;
    translate([outer_L/2, wall + 1, notch_z1])
        rotate([90, 0, 0])
            linear_extrude(height = wall + 2)
                translate([-nx/2, 0])
                    rounded_rect(nx, nz, notch_r);
}

// -----------------------------------------------------------------
// SALIDA DE ANTENA — pared superior (+Y). Con la caja colgada, esta
// pared mira al cielo: el bulkhead SMA la atraviesa con eje vertical
// y la antena enroscada por fuera queda de pie (polarización correcta).
// El refuerzo va por DENTRO para que la cara exterior quede plana y la
// tuerca/arandela asienten bien.
// -----------------------------------------------------------------
module antenna_boss_inner() {
    // Truncado por arriba para no chocar con el faldón de la tapa, que
    // baja lid_skirt_h pegado a esta pared.
    intersection() {
        translate([antenna_x, inner_W + wall, antenna_z])
            rotate([90, 0, 0])
                cylinder(d = antenna_boss_d, h = antenna_boss_h);
        translate([0, 0, -1])
            cube([outer_L, outer_W, base_h - lid_skirt_h - 0.5 + 1]);
    }
}

module antenna_hole() {
    translate([antenna_x, outer_W + 1, antenna_z])
        rotate([90, 0, 0])
            cylinder(d = antenna_conn_d, h = wall + antenna_boss_h + 2);
}

module base() {
    difference() {
        union() {
            base_shell();
            pcb_standoffs();
            corner_bosses();
            antenna_boss_inner();
        }
        front_notch();
        antenna_hole();
    }
}

// ---------------------------------------------------------------------
// 6a. BANDEJA DEL HELTEC — cuelga del interior de la tapa, sostiene la
//     placa por sus bordes (no tiene agujeros de montaje propios).
//     Abierta hacia -Y para que salgan los pines/cables de conexión.
// ---------------------------------------------------------------------
module heltec_tray() {
    l = heltec_L + 2*heltec_fit_clear;
    w = heltec_W + 2*heltec_fit_clear;
    wt = 2.0; // espesor de las paredes del marco
    translate([heltec_cx - l/2, heltec_cy - w/2, -tray_wall_h]) {
        // marco: 3 paredes (izquierda, derecha, la del fondo en +Y);
        // el lado -Y queda abierto para los pines/cables del Heltec.
        difference() {
            cube([l, w, tray_wall_h]);
            translate([wt, -1, -1])
                cube([l - 2*wt, w - wt + 1, tray_wall_h + 2]);
        }
        // lengüetas que retienen el borde de la placa por abajo
        translate([0, w - tray_lip, 0]) cube([l, tray_lip, tray_lip]);
        translate([0, 0, 0]) cube([tray_lip, w, tray_lip]);
        translate([l - tray_lip, 0, 0]) cube([tray_lip, w, tray_lip]);
    }
}

// ---------------------------------------------------------------------
// 6b. DETALLES COSMÉTICOS DE LA TAPA — panel hundido tipo "placa de
//     control" y texto grabado. Puramente decorativos: se recortan por
//     encima de todo lo demás y no alteran ningún hueco funcional.
// ---------------------------------------------------------------------
module control_panel_recess() {
    translate([heltec_cx - panel_w/2, panel_cy - panel_h/2, lid_t - panel_depth])
        linear_extrude(height = panel_depth + 1)
            rounded_rect(panel_w, panel_h, panel_r);
}

module brand_text() {
    translate([outer_L/2, corner_inset + 9, lid_t - 0.5])
        linear_extrude(height = 0.7)
            text("INGELTRON  ·  CONTROL AIREADOR",
                 size = 4.2, halign = "center", valign = "center");
}

// ---------------------------------------------------------------------
// 6. TAPA — placa plana + faldón de sello + bandeja Heltec + botones
// ---------------------------------------------------------------------
module lid() {
    corner_clear_d = corner_boss_pilot + 0.6; // holgura para tornillo M3
    window_w = heltec_bezel_w + 2*window_margin;
    window_h = heltec_bezel_h + 2*window_margin;

    difference() {
        union() {
            // Domo tipo cápsula (misma huella que la base) — el faldón de
            // abajo no se ve afectado por el redondeo, sigue siendo el
            // mismo anillo recto que sella contra la base.
            difference() {
                pillow_solid(outer_L, outer_W, lid_t, dome_r);
                // Vaciado: pared recta con esquinas redondeadas, abierta
                // por abajo (se conecta con la cavidad de la base). Solo
                // válida mientras el domo tiene sección constante (desde
                // z=0 hasta donde empieza a redondearse hacia la cúpula,
                // z=lid_t-dome_r); más arriba de eso la cavidad se detiene
                // con margen, porque ahí la superficie exterior ya se está
                // encogiendo y una pared recta terminaría asomando por
                // fuera del domo. El capuchón queda macizo — la ventana,
                // los botones y el texto igual se recortan sin problema,
                // solo que ahí hay más plástico (compromiso aceptado por
                // robustez).
                dome_cavity_top = lid_t - dome_r - 3;
                translate([dome_wall, dome_wall, -30])
                    linear_extrude(height = 30 + dome_cavity_top)
                        rounded_rect(outer_L - 2*dome_wall, outer_W - 2*dome_wall,
                                     max(dome_r - dome_wall, 0.5));
            }
            // Faldón que se inserta en la cavidad de la base (sello)
            translate([wall + fit_clear, wall + fit_clear, -lid_skirt_h]) {
                linear_extrude(height = lid_skirt_h)
                    difference() {
                        rounded_rect(inner_L - 2*fit_clear, inner_W - 2*fit_clear,
                                     max(corner_r - wall, 0.1));
                        translate([2, 2])
                            rounded_rect(inner_L - 2*fit_clear - 4,
                                         inner_W - 2*fit_clear - 4,
                                         max(corner_r - wall - 2, 0.1));
                    }
            }
            heltec_tray();
        }
        // Agujeros pasantes para los tornillos de las esquinas
        positions = [
            [corner_inset, corner_inset],
            [outer_L - corner_inset, corner_inset],
            [corner_inset, outer_W - corner_inset],
            [outer_L - corner_inset, outer_W - corner_inset],
        ];
        for (p = positions)
            translate([p[0], p[1], -1])
                cylinder(d = corner_clear_d, h = lid_t + 2);

        // Ventana de la pantalla OLED — centrada sobre la bandeja del Heltec
        translate([heltec_cx - window_w/2, heltec_cy - window_h/2, -1])
            linear_extrude(height = lid_t + 2)
                square([window_w, window_h]);

        // Botones START / STOP, debajo de la bandeja — centrados en X sobre
        // el propio Heltec (heltec_cx) para que queden agrupados con la
        // pantalla como un solo panel, en vez de centrados en la caja.
        translate([heltec_cx - button_gap/2, outer_W - button_y_from_top, -1])
            cylinder(d = button_d, h = lid_t + 2);
        translate([heltec_cx + button_gap/2, outer_W - button_y_from_top, -1])
            cylinder(d = button_d, h = lid_t + 2);

        // Detalles cosméticos (no funcionales)
        control_panel_recess();
        brand_text();
    }
}

// ---------------------------------------------------------------------
// 7. VISTA DE ENSAMBLE — separar base y tapa para imprimir/inspeccionar
// ---------------------------------------------------------------------
EXPLODE = 40; // separación vertical solo para visualizar (poner en 0 para exportar cerrado)

// PART: "assembly" (por defecto), "base" o "lid" — útil para exportar cada
// pieza por separado sin editar el archivo, ej: openscad -D PART=\"base\" ...
PART = "assembly";

if (PART == "base") base();
else if (PART == "lid") lid();
else {
    base();
    translate([0, 0, base_h + EXPLODE]) lid();
}
