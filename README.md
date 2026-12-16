# Servo ESP32-C3

Le projet fournit deux firmwares :

- `esphome.yaml` : configuration ESPHome documentée ci-dessous ;
- `platformio.ini` et `src/main.cpp` : version PlatformIO/Arduino avec point
  d'accès local, interface web et mouvement automatique.

## Câblage

| SG90 | ESP32-C3 Mini |
| --- | --- |
| Signal | GPIO4 |
| Alimentation | 5 V externe stable |
| Masse | GND commun avec l'ESP32-C3 |

La broche du signal peut être changée dans `esphome.yaml`, sous la sortie
`ledc`.

Ne pas alimenter le SG90 depuis la sortie 3,3 V de l'ESP32-C3.

## Configuration

Copiez `secrets.example.yaml` vers `secrets.yaml`, puis renseignez les
identifiants. Le fichier `secrets.yaml` est ignoré par Git.

Pour la version PlatformIO, copiez `include/secrets.example.h` vers
`include/secrets.h`. Ce second fichier contenant les identifiants est
également ignoré par Git.

## Version ESPHome

- Puissance TX : 8,5 dBm
- Point d'accès local : désactivé
- Angle initial : 90 degrés
- Mouvement automatique : désactivé

## Utilisation

Compiler :

```sh
esphome compile esphome.yaml
```

Téléverser en USB :

```sh
esphome upload esphome.yaml --device /dev/ttyACM0
```

## Interfaces

- Page web : `http://esp32-servo.local:1000/`
- API native ESPHome : port `6053`
- Modbus TCP : port `502`
- Unité Modbus : `1`
- Registre holding `0` : angle du servo, entier non signé de 0 à 180
- Fonctions Modbus supportées pour ce registre : `0x03`, `0x04`, `0x06`,
  `0x10`

Exemple de lecture du registre 0 avec `mbpoll` :

```sh
mbpoll -m tcp -a 1 -r 0 -c 1 -t 0 esp32-servo.local
```

Les commandes web, Home Assistant et Modbus mettent à jour la même entité
`Angle servo`.

## Version PlatformIO

Compiler :

```sh
pio run
```

Téléverser :

```sh
pio run --target upload
```

La version PlatformIO démarre un point d'accès `ESP32-C3-Servo`, sert une page
web sur `http://192.168.4.1/` et alterne automatiquement l'angle du servo
toutes les cinq secondes.
