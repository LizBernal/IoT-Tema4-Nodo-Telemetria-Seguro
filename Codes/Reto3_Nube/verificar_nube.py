# verificar_nube.py - Reto 3: comprueba en ThingSpeak que las lecturas
# llegaron EN ORDEN, SIN DUPLICADOS y SIN HUECOS (usa field4 = seq).
# Requisito: pip install requests

import requests

CHANNEL_ID = "3596657"          # tu Channel ID
READ_KEY = "RX6FPNV6FRY63IW7"    # Read API Key (vacio si el canal es publico)

url = f"https://api.thingspeak.com/channels/{CHANNEL_ID}/feeds.json"
r = requests.get(url, params={"api_key": READ_KEY, "results": 8000}, timeout=15)
r.raise_for_status()
feeds = r.json()["feeds"]

filas = [(f["created_at"], int(float(f["field4"])))
         for f in feeds if f.get("field4") not in (None, "")]
print(f"Entradas en la nube con seq: {len(filas)}")
if not filas:
    raise SystemExit("No hay datos todavia.")

seqs = [s for _, s in filas]
duplicados = sorted({s for s in seqs if seqs.count(s) > 1})
desordenados = [(a, b) for a, b in zip(seqs, seqs[1:]) if b < a]
huecos = [(a, b) for a, b in zip(sorted(set(seqs)), sorted(set(seqs))[1:]) if b - a > 1]

print(f"Rango de seq: {min(seqs)} .. {max(seqs)}")
print("Duplicados:", duplicados or "ninguno")
print("Fuera de orden:", desordenados or "ninguno")
print("Huecos (lecturas perdidas):", huecos or "ninguno")

# Pausas largas entre lecturas = periodos sin conexion que se recuperaron
from datetime import datetime
fmt = "%Y-%m-%dT%H:%M:%SZ"
tiempos = [datetime.strptime(t, fmt) for t, _ in filas]
for (t1, s1), (t2, s2) in zip(zip(tiempos, seqs), zip(tiempos[1:], seqs[1:])):
    if (t2 - t1).total_seconds() > 60 and s2 == s1 + 1:
        print(f"Aviso: {int((t2-t1).total_seconds())} s entre seq {s1} y {s2} "
              f"(el nodo estaba sin medir u hora no sincronizada)")

if not duplicados and not desordenados and not huecos:
    print("\nOK: todas las lecturas llegaron en orden, sin duplicados ni perdidas.")
