"""Locales donde se entra, lugares con nombre y textos del mapa.

Las comisarias, los hospitales, las estaciones, los parques y los mercados estan donde estan en la realidad (Overture Maps). Los comercios de
la historia son inventados: se ponen en una vivienda real de la calle que toca, y ninguno lleva el nombre de un negocio que exista."""
import math

import numpy as np

from comun import xz
from territorios import CLAVE

# El orden es el numero de interior (herramientas/interiores.cpp): el mismo que en GTA VI TSE, y al final los propios
KINDS = ["casa", "depto", "market", "gas", "clothes", "cafe", "food", "garage", "dealer", "hospital", "police", "bank", "gym", "bar", "taxi", "motel", "oficina", "varadero", "casa2", "casa3", "armeria", "penal"]
# nombre, clase, longitud, latitud, estilo, plantas, rotulo
L = [
    ("Casa de los Salazar", "casa", -77.0022, -11.9570, "Casa", 2, ""),
    ("Cuarto de Mateo", "depto", -77.0060, -11.9836, "Walkup", 3, "Se alquila"),
    ("Bodega Doña Julia", "market", -77.0012, -11.9585, "Shops", 2, "Bodega Doña Julia"),
    ("Bodega El Progreso", "market", -76.9880, -11.9455, "Shops", 2, "Bodega El Progreso"),
    ("Minimarket San Carlos", "market", -77.0062, -11.9860, "Shops", 3, "Minimarket San Carlos"),
    ("Bodega Los Sauces", "market", -76.9950, -12.0060, "Shops", 2, "Bodega Los Sauces"),
    ("Minimarket Zárate", "market", -76.9975, -12.0240, "Shops", 3, "Minimarket Zárate"),
    ("Bodega Campoy", "market", -76.9680, -12.0215, "Shops", 2, "Bodega Campoy"),
    ("Galería Canto Grande", "clothes", -76.9945, -11.9690, "Mall", 3, "Galería Canto Grande"),
    ("Galería Los Jardines", "clothes", -77.0050, -12.0080, "Mall", 3, "Galería Los Jardines"),
    ("Juguería La Selvática", "cafe", -76.9985, -11.9745, "Shops", 2, "Juguería La Selvática"),
    ("Cafetín El Paradero", "cafe", -76.9885, -11.9600, "Shops", 2, "Cafetín El Paradero"),
    ("Pollería El Buen Sabor", "food", -77.0072, -11.9842, "Shops", 3, "Pollería El Buen Sabor"),
    ("Chifa Dragón Feliz", "food", -77.0000, -12.0225, "Shops", 3, "Chifa Dragón Feliz"),
    ("Cevichería El Puerto", "food", -77.0085, -12.0035, "Shops", 2, "Cevichería El Puerto"),
    ("Picantería La Tía Rosa", "food", -76.9830, -11.9500, "Shops", 2, "Picantería La Tía Rosa"),
    ("Taller Hermanos Quispe", "garage", -76.9922, -11.9700, "Warehouse", 1, "Taller Quispe Hnos"),
    ("Mecánica Zárate", "garage", -77.0040, -12.0265, "Warehouse", 1, "Mecánica Zárate"),
    ("Autos Canto Grande", "dealer", -77.0090, -11.9950, "Mall", 2, "Autos Canto Grande"),
    ("Hospital San Juan de Lurigancho", "hospital", -76.9998, -11.9665, "Hospital", 4, "Hospital S J L"),
    ("Hospital Aurelio Díaz Ufano", "hospital", -76.9850, -11.9665, "Hospital", 3, "Hospital Díaz Ufano"),
    ("Centro de Salud Campoy", "hospital", -76.9600, -12.0215, "Hospital", 3, "C S Campoy"),
    ("Comisaría Bayóvar", "police", -76.9917, -11.9524, "Civic", 2, "Comisaría Bayóvar"),
    ("Comisaría 10 de Octubre", "police", -76.9885, -11.9447, "Civic", 2, "Comisaría 10 de Octubre"),
    ("Comisaría Mariscal Cáceres", "police", -76.9812, -11.9493, "Civic", 2, "Comisaría M Cáceres"),
    ("Comisaría Canto Rey", "police", -76.9956, -11.9760, "Civic", 2, "Comisaría Canto Rey"),
    ("Comisaría Santa Elizabeth", "police", -77.0150, -11.9870, "Civic", 2, "Comisaría Sta Elizabeth"),
    ("Comisaría La Huayrona", "police", -77.0068, -11.9942, "Civic", 2, "Comisaría La Huayrona"),
    ("Comisaría Zárate", "police", -77.0013, -12.0271, "Civic", 3, "Comisaría Zárate"),
    ("Comisaría Caja de Agua", "police", -77.0157, -12.0259, "Civic", 2, "Comisaría Caja de Agua"),
    ("Comisaría Campoy", "police", -76.9664, -12.0222, "Civic", 2, "Comisaría Campoy"),
    ("Banco del Valle", "bank", -77.0052, -12.0052, "Office", 4, "Banco del Valle"),
    ("Caja Canto Grande", "bank", -76.9938, -11.9680, "Office", 3, "Caja Canto Grande"),
    ("Gimnasio Titán", "gym", -77.0020, -11.9770, "Shops", 3, "Gimnasio Titán"),
    ("Bar El Rinconcito", "bar", -76.9900, -11.9560, "Shops", 2, "Bar El Rinconcito"),
    ("Peña La Jarana", "bar", -77.0030, -12.0165, "Shops", 2, "Peña La Jarana"),
    ("Paradero Los Halcones", "taxi", -76.9870, -11.9565, "Shops", 1, "Asoc Los Halcones"),
    ("Hostal Las Palmeras", "motel", -77.0085, -12.0190, "Walkup", 4, "Hostal Las Palmeras"),
    ("Estudio Jurídico Paredes", "oficina", -77.0045, -12.0095, "Office", 3, "Estudio Jurídico"),
    ("Almacén La Esperanza", "oficina", -76.9905, -12.0265, "Warehouse", 2, "Almacén La Esperanza"),
    ("Cochera Los Halcones", "varadero", -76.9860, -11.9540, "Warehouse", 1, "Cochera Los Halcones"),
    ("Caza y Pesca El Cóndor", "armeria", -77.0075, -12.0125, "Shops", 2, "Caza y Pesca El Cóndor"),
    ("Grifo Bayóvar", "gas", -76.9868, -11.9612, "Gas", 1, "Grifo Bayóvar"),
    ("Grifo San Carlos", "gas", -77.0090, -11.9870, "Gas", 1, "Grifo San Carlos"),
    ("Grifo Las Flores", "gas", -77.0100, -12.0060, "Gas", 1, "Grifo Las Flores"),
    ("Grifo Zárate", "gas", -76.9925, -12.0235, "Gas", 1, "Grifo Zárate"),
    ("Grifo Campoy", "gas", -76.9720, -12.0245, "Gas", 1, "Grifo Campoy"),
]
# Los del este, detras de los de San Juan de Lurigancho: el numero de un local es para siempre (lo guardan las partidas). Primero los que se pueden atracar, para
# que entren en la memoria de atracos (Cases::kShops, 128; las partidas de SJL Stories guardan los 64 primeros). Comisarias y hospitales, donde los pone el dato abierto; los comercios, inventados, en una casa real
L_ESTE = [
    ("Bodega Los Cerros", "market", -76.9990, -12.0465, "Shops", 2, ""), ("Minimarket La Cultura", "market", -76.9705, -12.0465, "Shops", 3, ""), ("Bodega Vitarte", "market", -76.9185, -12.0278, "Shops", 2, ""),
    ("Bodega Huaycán", "market", -76.8215, -12.0120, "Shops", 2, ""), ("Bodega La Cantuta", "market", -76.6990, -11.9385, "Shops", 2, ""), ("Bodega El Sol", "market", -76.7690, -11.9765, "Shops", 2, ""), ("Minimarket Huachipa", "market", -76.9400, -12.0155, "Shops", 2, ""),
    ("Galería Los Ficus", "clothes", -76.9735, -12.0520, "Mall", 3, ""), ("Galería Carretera Central", "clothes", -76.9210, -12.0262, "Mall", 3, ""),
    ("Pollería El Agustino Dorado", "food", -76.9975, -12.0440, "Shops", 2, ""), ("Chifa Jade", "food", -76.9690, -12.0505, "Shops", 3, ""), ("Anticuchería La Chosicana", "food", -76.6960, -11.9370, "Shops", 2, ""),
    ("Caja Valle del Rímac", "bank", -76.9665, -12.0440, "Office", 4, ""), ("Banco del Oriente", "bank", -76.9160, -12.0250, "Office", 3, ""), ("Autos Separadora", "dealer", -76.9560, -12.0600, "Mall", 2, ""),
    ("Juguería Salamanca", "cafe", -76.9875, -12.0735, "Shops", 2, ""), ("Cafetín Santa Clara", "cafe", -76.8850, -12.0160, "Shops", 2, ""), ("Recreo El Huarango", "food", -76.9000, -12.0035, "Shops", 2, ""),
    ("Taller El Pino", "garage", -76.9930, -12.0450, "Warehouse", 1, ""), ("Mecánica La Atarjea", "garage", -76.9640, -12.0350, "Warehouse", 1, ""), ("Taller Huaycán", "garage", -76.8260, -12.0140, "Warehouse", 1, ""), ("Mecánica Chosica", "garage", -76.7060, -11.9420, "Warehouse", 1, ""),
    ("Grifo Riva Agüero", "gas", -76.9960, -12.0380, "Gas", 1, ""), ("Grifo Ruiseñores", "gas", -76.9680, -12.0420, "Gas", 1, ""), ("Grifo Nicolás Ayllón", "gas", -76.9050, -12.0230, "Gas", 1, ""), ("Grifo Huachipa", "gas", -76.9300, -12.0125, "Gas", 1, ""),
    ("Grifo Ñaña", "gas", -76.8260, -11.9930, "Gas", 1, ""), ("Grifo Chosica", "gas", -76.7010, -11.9390, "Gas", 1, ""), ("Hostal El Sol de Chosica", "motel", -76.6970, -11.9350, "Walkup", 4, ""), ("Gimnasio Mayorazgo", "gym", -76.9430, -12.0560, "Shops", 3, ""), ("Bar La Carretera", "bar", -76.9120, -12.0245, "Shops", 2, ""),
    ("Hospital Hipólito Unanue", "hospital", -76.9921, -12.0410, "Hospital", 4, "real"), ("Hospital Hermilio Valdizán", "hospital", -76.9459, -12.0467, "Hospital", 3, "real"), ("Hospital Vitarte", "hospital", -76.9236, -12.0269, "Hospital", 4, "real"), ("Hospital de Huaycán", "hospital", -76.8201, -12.0157, "Hospital", 3, "real"), ("Hospital José Agurto Tello", "hospital", -76.6935, -11.9344, "Hospital", 3, "real"),
    ("Comisaría El Agustino", "police", -76.9976, -12.0494, "Civic", 2, "real"), ("Comisaría Villa Hermosa", "police", -76.9887, -12.0414, "Civic", 2, "real"), ("Comisaría de Santa Anita", "police", -76.9767, -12.0448, "Civic", 2, "real"), ("Comisaría de Salamanca", "police", -76.9887, -12.0757, "Civic", 2, "real"), ("Comisaría de Vitarte", "police", -76.9196, -12.0260, "Civic", 2, "real"),
    ("Comisaría Santa Clara", "police", -76.8843, -12.0169, "Civic", 2, "real"), ("Comisaría Huachipa", "police", -76.9374, -12.0146, "Civic", 2, "real"), ("Comisaría de Chaclacayo", "police", -76.7655, -11.9771, "Civic", 2, "real"),
]
# Lima centro, detras de los del este y con la misma regla: los 36 primeros entran en la memoria de atracos. Los comercios son inventados; los hospitales y las comisarias,
# con su nombre y donde los pone el dato abierto
L_CENTRO = [
    ("Bodega Amazonas", "market", -77.0205, -12.0480, "Shops", 2, ""), ("Minimarket La Colmena", "market", -77.0365, -12.0515, "Shops", 3, ""), ("Bodega Habich", "market", -77.0555, -12.0225, "Shops", 2, ""), ("Minimarket Avenida Perú", "market", -77.0800, -12.0300, "Shops", 3, ""),
    ("Bodega Condevilla", "market", -77.0870, -12.0190, "Shops", 2, ""), ("Bodega Alcázar", "market", -77.0260, -12.0290, "Shops", 2, ""), ("Minimarket Matute", "market", -77.0240, -12.0710, "Shops", 3, ""), ("Bodega Mirones", "market", -77.0680, -12.0500, "Shops", 2, ""),
    ("Minimarket Universitaria", "market", -77.0800, -12.0040, "Shops", 3, ""), ("Bodega Amancaes", "market", -77.0300, -12.0150, "Shops", 2, ""),
    ("Galería El Hilo Dorado", "clothes", -77.0135, -12.0665, "Mall", 4, ""), ("Galería Puntada Fina", "clothes", -77.0150, -12.0690, "Mall", 4, ""), ("Galería Los Portales", "clothes", -77.0338, -12.0492, "Mall", 3, ""),
    ("Chifa Perla de Oriente", "food", -77.0245, -12.0510, "Shops", 3, ""), ("Pollería Malambo", "food", -77.0310, -12.0370, "Shops", 2, ""), ("Anticuchería Doña Meche", "food", -77.0190, -12.0495, "Shops", 2, ""), ("Cevichería La Victoriana", "food", -77.0210, -12.0660, "Shops", 2, ""), ("Pollería El Tizón", "food", -77.0880, -12.0310, "Shops", 2, ""),
    ("Café El Jirón", "cafe", -77.0320, -12.0480, "Shops", 2, ""), ("Juguería Caquetá", "cafe", -77.0420, -12.0290, "Shops", 2, ""), ("Peña Barrios Altos", "bar", -77.0185, -12.0500, "Shops", 2, ""), ("Bar La Alameda", "bar", -77.0270, -12.0380, "Shops", 2, ""),
    ("Banco de la Plaza", "bank", -77.0325, -12.0495, "Office", 4, ""), ("Caja Gamarra", "bank", -77.0125, -12.0645, "Office", 4, ""), ("Caja Lima Norte", "bank", -77.0690, -12.0100, "Office", 3, ""), ("Autos México", "dealer", -77.0200, -12.0740, "Mall", 2, ""),
    ("Taller La Parada", "garage", -77.0090, -12.0640, "Warehouse", 1, ""), ("Mecánica Perú", "garage", -77.0760, -12.0295, "Warehouse", 1, ""), ("Grifo Alfonso Ugarte", "gas", -77.0425, -12.0540, "Gas", 1, ""), ("Grifo Zarumilla", "gas", -77.0520, -12.0290, "Gas", 1, ""),
    ("Grifo Canadá", "gas", -77.0160, -12.0830, "Gas", 1, ""), ("Grifo José Granda", "gas", -77.0800, -12.0160, "Gas", 1, ""), ("Grifo Argentina", "gas", -77.0690, -12.0430, "Gas", 1, ""), ("Hostal La Colmena", "motel", -77.0385, -12.0500, "Walkup", 4, ""), ("Hostal Tomás Valle", "motel", -77.0650, -12.0130, "Walkup", 4, ""), ("Gimnasio El Porvenir", "gym", -77.0170, -12.0640, "Shops", 3, ""),
    ("Hospital Nacional Dos de Mayo", "hospital", -77.0154, -12.0558, "Hospital", 4, "real"), ("Hospital Nacional Arzobispo Loayza", "hospital", -77.0442, -12.0502, "Hospital", 4, "real"), ("Hospital Nacional Guillermo Almenara", "hospital", -77.0224, -12.0595, "Hospital", 5, "real"), ("Hospital Nacional Cayetano Heredia", "hospital", -77.0550, -12.0228, "Hospital", 4, "real"),
    ("Comisaría de San Andrés", "police", -77.0235, -12.0512, "Civic", 2, "real"), ("Comisaría de Monserrat", "police", -77.0393, -12.0413, "Civic", 2, "real"), ("Comisaría Alfonso Ugarte", "police", -77.0416, -12.0572, "Civic", 2, "real"), ("Comisaría Cotabambas", "police", -77.0342, -12.0582, "Civic", 2, "real"),
    ("Comisaría Rímac", "police", -77.0280, -12.0396, "Civic", 2, "real"), ("Comisaría Ciudad y Campo", "police", -77.0283, -12.0244, "Civic", 2, "real"), ("Comisaría San Martín de Porres", "police", -77.0559, -12.0257, "Civic", 2, "real"), ("Comisaría Condevilla", "police", -77.0855, -12.0204, "Civic", 2, "real"),
    ("Comisaría de Barboncito", "police", -77.0700, -12.0309, "Civic", 2, "real"), ("Comisaría La Victoria", "police", -77.0259, -12.0631, "Civic", 2, "real"), ("Comisaría de Apolo", "police", -77.0099, -12.0714, "Civic", 2, "real"), ("Comisaría San Cosme", "police", -77.0076, -12.0644, "Civic", 2, "real"),
]
assert all(q[1] not in ("hospital", "police") for q in L_CENTRO[:36]) and len({q[0] for q in L_CENTRO}) == len(L_CENTRO)
# Los siete distritos del sur, detras de los del centro. Los comercios son inventados; hospitales y comisarias, con su nombre y donde los pone el dato abierto
L_SUR = [
    ("Bodega Circunvalación", "market", -76.9975, -12.0745, "Shops", 2, ""), ("Minimarket Las Artes", "market", -76.9990, -12.0990, "Shops", 3, ""), ("Minimarket Marsano", "market", -77.0000, -12.1330, "Shops", 3, ""), ("Bodega Los Héroes", "market", -76.9700, -12.1600, "Shops", 2, ""),
    ("Bodega Pachacútec", "market", -76.9510, -12.1660, "Shops", 2, ""), ("Bodega Tablada", "market", -76.9290, -12.1930, "Shops", 2, ""), ("Bodega El Triángulo", "market", -76.9380, -12.2080, "Shops", 2, ""), ("Bodega Primer Sector", "market", -76.9430, -12.2000, "Shops", 2, ""),
    ("Galería Higuereta", "clothes", -77.0010, -12.1275, "Mall", 3, ""), ("Galería El Trébol", "clothes", -76.9400, -12.1990, "Mall", 2, ""), ("Mueblería Separadora", "clothes", -76.9290, -12.2050, "Mall", 2, ""),
    ("Chifa Aviación", "food", -77.0005, -12.0950, "Shops", 3, ""), ("Cevichería Surquillo", "food", -77.0180, -12.1130, "Shops", 2, ""), ("Pollería San Juan", "food", -76.9720, -12.1550, "Shops", 2, ""), ("Anticuchería La Arena", "food", -76.9400, -12.2140, "Shops", 2, ""), ("Chifa Nueva Esperanza", "food", -76.9330, -12.1790, "Shops", 2, ""),
    ("Café Chacarilla", "cafe", -76.9880, -12.1120, "Shops", 2, ""), ("Juguería Higuereta", "cafe", -76.9980, -12.1290, "Shops", 2, ""), ("Bar El Viñedo", "bar", -77.0060, -12.1460, "Shops", 2, ""),
    ("Banco de San Borja", "bank", -76.9960, -12.1000, "Office", 5, ""), ("Caja del Cono Sur", "bank", -76.9690, -12.1590, "Office", 3, ""), ("Caja Industrial", "bank", -76.9330, -12.2100, "Office", 3, ""), ("Autos Benavides", "dealer", -76.9900, -12.1290, "Mall", 2, ""),
    ("Taller Villa María", "garage", -76.9450, -12.1640, "Warehouse", 1, ""), ("Mecánica El Sol", "garage", -76.9350, -12.2150, "Warehouse", 1, ""), ("Grifo Javier Prado", "gas", -76.9940, -12.0870, "Gas", 1, ""), ("Grifo Marsano", "gas", -77.0040, -12.1210, "Gas", 1, ""), ("Grifo Atocongo", "gas", -76.9820, -12.1480, "Gas", 1, ""),
    ("Grifo Lima", "gas", -76.9370, -12.1660, "Gas", 1, ""), ("Grifo Velasco", "gas", -76.9380, -12.2200, "Gas", 1, ""), ("Hostal Panamericana", "motel", -76.9760, -12.1500, "Walkup", 4, ""), ("Gimnasio Surco", "gym", -76.9950, -12.1400, "Shops", 3, ""),
    ("Instituto de Enfermedades Neoplásicas", "hospital", -76.9983, -12.1124, "Hospital", 6, "real"), ("Instituto de Salud del Niño", "hospital", -76.9924, -12.0861, "Hospital", 5, "real"), ("Hospital María Auxiliadora", "hospital", -76.9586, -12.1610, "Hospital", 4, "real"),
    ("Hospital de Emergencias VES", "hospital", -76.9343, -12.2329, "Hospital", 4, "real"), ("Hospital Uldarico Rocca", "hospital", -76.9321, -12.2111, "Hospital", 3, "real"),
    ("Comisaría de San Luis", "police", -76.9996, -12.0731, "Civic", 2, "real"), ("Comisaría de San Borja", "police", -76.9992, -12.1055, "Civic", 2, "real"), ("Comisaría de Surquillo", "police", -77.0225, -12.1189, "Civic", 2, "real"), ("Comisaría Monterrico", "police", -76.9736, -12.0948, "Civic", 2, "real"),
    ("Comisaría de Sagitario", "police", -76.9967, -12.1648, "Civic", 2, "real"), ("Comisaría San Juan de Miraflores", "police", -76.9752, -12.1580, "Civic", 2, "real"), ("Comisaría Villa María del Triunfo", "police", -76.9479, -12.1657, "Civic", 2, "real"), ("Comisaría Nueva Esperanza", "police", -76.9226, -12.1676, "Civic", 2, "real"),
    ("Comisaría Villa El Salvador", "police", -76.9385, -12.2126, "Civic", 2, "real"), ("Comisaría Laderas de Villa", "police", -76.9576, -12.1907, "Civic", 2, "real"),
]
assert len({q[0] for q in L_SUR + L_CENTRO}) == len(L_SUR) + len(L_CENTRO)
LETRA = {"market": "tienda", "clothes": "tienda", "food": "comida", "cafe": "comida", "bar": "comida", "bank": "banco", "dealer": "tienda", "garage": "taller", "gas": "grifo", "motel": "hotel", "gym": "ocio", "hospital": "salud", "police": "institucion"}
# Lugares de la historia: longitud y latitud, o metros en el mundo. mundo.py los lleva a la vereda mas cercana
PLACES = [("Mirador de Huáscar", 2798, 10884), ("Losa del barrio", -77.0030, -11.9590), ("Óvalo de Bayóvar", -76.9876, -11.9590), ("Escalera del cerro", -77.0040, -11.9550), ("Puente nuevo", -77.0085, -12.0330), ("Malecón Checa", -76.9900, -12.0300),
          ("Subida a Mariátegui", -76.9860, -11.9345), ("Quebrada de Canto Grande", -76.9740, -11.9370), ("Fin de la pista", -76.9640, -11.9190), ("Cruz de Motupe alta", -76.9720, -11.9400)]


# Estaciones subterraneas de la Linea 2: el tren no se ve ni se usa; en la calle queda la senal, en el punto que da el dato
PLACES_ESTE = []
TILDES = {"Jesus": "Jesús", "Tupac": "Túpac", "Corazon": "Corazón", "Caceres": "Cáceres", "Zarate": "Zárate", "Fe Y": "Fe y", "Hilarion": "Hilarión", "Benigno Ballon": "Benigno Ballón", "chavin": "Chavín", "Americas": "Américas", "Gabiel": "Gabriel", "vencedores": "Vencedores", "el trébol": "El Trébol", "Parque N 1": "Parque Nº 1"}
FUERA = ("plaza vea", "cumbia", "nacional lima", "en huaraz", "minimarket", "plaza de la")   # marcas comerciales y nombres que no son de lugares


def pulido(n):
    """Los datos abiertos los escribe mucha gente: mayusculas, tildes y coletillas, a una sola forma."""
    for c in (", SJL", " SJL", "- San Juan de Lurigancho", ", Zárate", " Farfan", " - Santa Anita", " - El Agustino", " - Ate", ", Ate", " - Chosica"):
        n = n.replace(c, "")
    w = [q.capitalize() if q.isupper() and len(q) > 2 else q for q in n.split()]
    w = [q.lower() if k and q in ("De", "Del", "En", "Y", "El", "Las") and w[k - 1] != "Mercado" else q for k, q in enumerate(w)]
    n = " ".join(w)
    for a, b in TILDES.items():
        n = n.replace(a, b)
    return n[:1].upper() + n[1:]


class Texts:
    def __init__(self):
        self.b = bytearray(b"\0")

    def add(self, t):
        k = t.encode() + b"\0"
        at = self.b.find(b"\0" + k)
        if at >= 0:
            return at + 1
        self.b.extend(k)
        return len(self.b) - len(k)

    def bytes(self):
        return bytes(self.b) + b"\0" * (-len(self.b) % 4)


def elegir(c, ST, lugares, stations, G, K, cons, hz, este=False):
    """Pone cada local en el edificio que mejor le va cerca de su sitio y prepara su puerta. Cambia estilo, plantas y rotulo en `c`.
    Los 63 rotulos de la textura son de San Juan de Lurigancho; los del `este` llevan letrero propio (vestir.py), que se escribe al acercarse."""
    global L, PLACES
    if este:
        L, PLACES = {"centro": L_CENTRO, "sur": L_SUR}.get(CLAVE, L_ESTE), PLACES_ESTE
    pois, used = [], set()
    solid = c["row"] & ~c["gone"]
    keep_id = np.cumsum(~c["gone"]) - 1
    q = xz(np.array([(l[2], l[3]) for l in L]))
    for k, (name, kind, _, _, st, fl, rot) in enumerate(L):
        w0, d0, wmax, dmax = {"Warehouse": (9, 9, 30, 30), "Hospital": (22, 16, 60, 45), "Mall": (14, 12, 34, 30), "Gas": (15, 13, 24, 22), "Civic": (10, 9, 26, 24), "Office": (8, 9, 18, 20)}.get(st, (6.5, 8, 12, 16))
        d = np.hypot(c["x"] - q[k, 0], c["z"] - q[k, 1])
        ok = np.nonzero(solid & (d < 420) & (c["w"] > 5) & (c["style"] != ST["Colegio"]) & ~np.isin(c["style"], [ST[q] for q in ("Catedral", "Palacio", "Acho") if q in ST]))[0]
        ok = np.array([i for i in ok if i not in used])
        lack = np.maximum(0, w0 - c["w"][ok]) + np.maximum(0, d0 - c["d"][ok])
        i = int(ok[np.argmin(d[ok] + 14 * lack + 25 * (K[c["edge"][ok]] > 4))])
        used.add(i)
        # Si el lote es pequeno para lo que va dentro, ocupa tambien los de al lado y los de detras
        W, D = float(np.clip(max(c["w"][i], w0), 0, wmax)), float(np.clip(max(c["d"][i], d0), 0, dmax))
        f = np.array([c["fx"][i], c["fz"][i]])
        front = np.array([c["x"][i], c["z"][i]]) + f * c["d"][i] / 2
        c["w"][i], c["d"][i] = W, D
        c["x"][i], c["z"][i] = front - f * D / 2
        r = np.array([f[1], -f[0]])
        dx, dz = c["x"] - c["x"][i], c["z"] - c["z"][i]
        hit = (np.abs(dx * r[0] + dz * r[1]) < W / 2 + c["w"] * .42) & (np.abs(dx * f[0] + dz * f[1]) < D / 2 + c["d"] * .42)
        hit[i] = False
        for j in used - {i}:
            hit[j] = False
        c["gone"][hit] = True
        solid &= ~hit
        c["style"][i], c["fl"][i], c["sign"][i] = ST[st], fl, 255 if este else k + 1 if rot else 0
        c["area"][i] = W * D
        if kind == "casa":
            c["look"][i], c["seed"][i] = 1 | 3 << 3, 0x4A25   # pintada, con reja y sin negocio abajo
        door = front + f * 1.2
        pois.append(dict(name=name, kind=kind, rotulo=(rot or name), real=rot == "real", i=i, door=(float(door[0]), float(G(*door)), float(door[1])), yaw=math.atan2(-f[0], -f[1])))
    # Decorado del capitulo 4: no esta en ningun sitio del distrito (ficticio); solo se llega por la historia
    if not este:
        pois.append(dict(name="Centro de reinserción", kind="penal", rotulo="", i=-1, door=(40.0, 200.0, 40.0), yaw=0.0))
    index = np.cumsum(~c["gone"]) - 1                 # numero que tendra al quitar los que sobran
    for p in pois:
        p["i2"] = int(index[p["i"]]) if p["i"] >= 0 else -2
    t = Texts()
    places = []
    for s in stations:
        places.append(("Estación " + s["name"], s["ex"], s["ez"]))
    for n, lo, la in PLACES:
        a, b = (lo, la) if lo > 0 else xz(np.array([(lo, la)]))[0]
        places.append((n, float(a), float(b)))
    seen = {n for n, *_ in places}
    bad = ("negros", "libre", "super", "mercado de ", "|", "whatsapp")
    for p in sorted(lugares, key=lambda p: -p["conf"]):
        n = pulido(p["name"])
        low = n.lower()
        good = ("mercado " in low and p["conf"] > .6 and not any(b in low for b in bad)) or (low.startswith(("parque ", "plaza ", "estadio ", "complejo deportivo", "universidad ")) and p["conf"] > .7)
        if good and not any(f in low for f in FUERA) and len(n) < 40 and n not in seen and all(math.hypot(p["x"] - a, p["z"] - b) > 70 for _, a, b in places) and len(places) < (150 if este else 110):
            seen.add(n)
            places.append((n, p["x"], p["z"]))
    return pois, places, t
