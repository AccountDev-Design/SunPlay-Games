"""Plan territorial de GTA LIMA CITY: los 50 distritos, en que etapa entra cada uno y con que territorio se construye.

Un TERRITORIO es un grupo de distritos que se genera de una vez. Uno ya construido no se vuelve a tocar: el siguiente se cose a el (costura.py) y solo se rehacen
los sectores de 468 m por los que pasa la frontera comun. Asi la ciudad crece sin rehacer lo terminado.

Ubigeo: codigo del INEI. Superficie: km2 del poligono que se usa (OpenStreetMap, relacion administrativa), medida en UTM 18S; la oficial, cuando se conoce, aparte."""
import os

# nombre en los datos, nombre oficial, ubigeo, provincia, etapa (0: ya construido; 1: esta; 2 en adelante: pendientes), superficie oficial (INEI) o None
DISTRITOS = [
    ("Ancón", "Ancón", "150102", "Lima", 4, None), ("Ate", "Ate", "150103", "Lima", 1, 77.72), ("Barranco", "Barranco", "150104", "Lima", 3, None),
    ("Breña", "Breña", "150105", "Lima", 2, None), ("Carabayllo", "Carabayllo", "150106", "Lima", 4, None), ("Chaclacayo", "Chaclacayo", "150107", "Lima", 1, None),
    ("Chorrillos", "Chorrillos", "150108", "Lima", 3, None), ("Cieneguilla", "Cieneguilla", "150109", "Lima", 5, None), ("Comas", "Comas", "150110", "Lima", 4, None),
    ("El Agustino", "El Agustino", "150111", "Lima", 1, 12.54), ("Independencia", "Independencia", "150112", "Lima", 4, None), ("Jesús María", "Jesús María", "150113", "Lima", 2, None),
    ("La Molina", "La Molina", "150114", "Lima", 3, None), ("La Victoria", "La Victoria", "150115", "Lima", 2, 8.74), ("Lima", "Lima (Cercado de Lima)", "150101", "Lima", 2, 21.98),
    ("Lince", "Lince", "150116", "Lima", 2, None), ("Los Olivos", "Los Olivos", "150117", "Lima", 4, None), ("Lurigancho", "Lurigancho-Chosica", "150118", "Lima", 1, 236.47),
    ("Lurín", "Lurín", "150119", "Lima", 5, None), ("Magdalena del Mar", "Magdalena del Mar", "150120", "Lima", 2, None), ("Miraflores", "Miraflores", "150122", "Lima", 3, None),
    ("Pachacámac", "Pachacámac", "150123", "Lima", 5, None), ("Pucusana", "Pucusana", "150124", "Lima", 5, None), ("Pueblo Libre", "Pueblo Libre", "150121", "Lima", 2, None),
    ("Puente Piedra", "Puente Piedra", "150125", "Lima", 4, None), ("Punta Hermosa", "Punta Hermosa", "150126", "Lima", 5, None), ("Punta Negra", "Punta Negra", "150127", "Lima", 5, None),
    ("Rímac", "Rímac", "150128", "Lima", 2, 11.87), ("San Bartolo", "San Bartolo", "150129", "Lima", 5, None), ("San Borja", "San Borja", "150130", "Lima", 3, None),
    ("San Isidro", "San Isidro", "150131", "Lima", 3, None), ("San Juan de Lurigancho", "San Juan de Lurigancho", "150132", "Lima", 0, 131.25), ("San Juan de Miraflores", "San Juan de Miraflores", "150133", "Lima", 5, None),
    ("San Luis", "San Luis", "150134", "Lima", 2, None), ("San Martín de Porres", "San Martín de Porres", "150135", "Lima", 2, 36.91), ("San Miguel", "San Miguel", "150136", "Lima", 2, None),
    ("Santa Anita", "Santa Anita", "150137", "Lima", 1, 10.69), ("Santa María del Mar", "Santa María del Mar", "150138", "Lima", 5, None), ("Santa Rosa", "Santa Rosa", "150139", "Lima", 4, None),
    ("Santiago de Surco", "Santiago de Surco", "150140", "Lima", 3, None), ("Surquillo", "Surquillo", "150141", "Lima", 3, None), ("Villa El Salvador", "Villa El Salvador", "150142", "Lima", 5, None),
    ("Villa María del Triunfo", "Villa María del Triunfo", "150143", "Lima", 5, None),
    ("Callao", "Callao", "070101", "Callao", 6, None), ("Bellavista", "Bellavista", "070102", "Callao", 6, None), ("Carmen de La Legua-Reynoso", "Carmen de la Legua-Reynoso", "070103", "Callao", 6, None),
    ("La Perla", "La Perla", "070104", "Callao", 6, None), ("La Punta", "La Punta", "070105", "Callao", 6, None), ("Mi Perú", "Mi Perú", "070107", "Callao", 6, None),
    ("Ventanilla", "Ventanilla", "070106", "Callao", 6, None),
]
assert len(DISTRITOS) == 50 and len({d[2] for d in DISTRITOS}) == 50 and sum(d[3] == "Callao" for d in DISTRITOS) == 7

# reja: sectores de 468 m. corre: cuantos sectores al oeste de la esquina de las etapas 0 y 1 nace la reja de ese territorio, siempre de 8 en 8 (un cuadro de
# poblacion, kTorus). Crecer hacia el este o el sur no cambia ninguna coordenada ya publicada; hacia el oeste cambia el numero de sector, no lo que hay dentro: mundo.py
# lleva lo viejo a la esquina nueva (correr.py) y copia sus paginas byte a byte, y el juego suma lo mismo a las partidas anteriores (game/storage/save.cpp)
TERRITORIOS = {
    "sjl": dict(reja=(33, 44), corre=0, distritos=["San Juan de Lurigancho"], sobre=[], linea1=True, recuadro=(-77.07, -12.07, -76.86, -11.80)),
    # Chaclacayo no estaba en la lista de la etapa: sin el, Chosica queda aislada, porque la Carretera Central lo atraviesa. Es el distrito de enlace
    "este": dict(reja=(92, 56), corre=0, distritos=["El Agustino", "Santa Anita", "Ate", "Lurigancho", "Chaclacayo"], sobre=["sjl"], linea1=False, recuadro=(-77.07, -12.09, -76.63, -11.80)),
    # Lima centro. San Martin de Porres llega 10,3 km al oeste de la esquina vieja: 24 sectores. La Linea 1 sigue de Caja de Agua a Arriola (linea1.sigue)
    "centro": dict(reja=(116, 60), corre=24, distritos=["Lima", "Rímac", "San Martín de Porres", "La Victoria"], sobre=["sjl", "este"], linea1="sigue", recuadro=(-77.145, -12.105, -76.985, -11.925)),
    # Los siete distritos por los que la Linea 1 va de Arriola a Villa El Salvador. La reja solo crece hacia el sur: no cambia ninguna coordenada publicada
    "sur": dict(reja=(116, 104), corre=24, distritos=["San Luis", "San Borja", "Surquillo", "Santiago de Surco", "San Juan de Miraflores", "Villa María del Triunfo", "Villa El Salvador"], sobre=["sjl", "este", "centro"], linea1="sigue", recuadro=(-77.045, -12.295, -76.855, -12.045)),
}
CLAVE = os.environ.get("TERRITORIO", "centro")
T = TERRITORIOS[CLAVE]
