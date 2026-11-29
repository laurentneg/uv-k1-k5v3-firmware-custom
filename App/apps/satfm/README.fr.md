# Sat FM

Sat FM est une application overlay de Doppler manuel pour un passage FM.
Elle copie le canal mémoire ou le VFO actif à l’ouverture, permet de modifier
ces fréquences, le CTCSS d’émission et le squelch, puis lance la correction
quand on appuie sur MENU. Elle ne stocke pas d’éphéméride, ne connaît pas l’heure UTC
et ne prédit pas le prochain passage. L’acquisition est l’appui sur MENU. La
fin du passage est cet instant plus la durée affichée.

Les fréquences, l’offset, le CTCSS et le squelch copiés au lancement sont une
copie de travail. Les modifier n’écrit pas le canal. EXIT n’appelle ni `vfo_stage` ni
`mr` : le chargeur reprogramme le BK4819 avec le canal ou le VFO qui était
sélectionné avant l’application.

[English](README.md)

## Préparer le canal

On programme le canal comme un relais :

- fréquence RX : la descente du satellite ;
- offset d’émission et son sens : l’écart qui donne la montée ;
- CTCSS d’émission : la tonalité d’accès, ou aucune ;
- largeur et puissance : celles du passage. L’application ne les change pas.
  `tx_prepare` charge cette puissance, puis seules la fréquence du
  synthétiseur et la tonalité d’émission sont réécrites.

Un VFO qui porte la même fréquence de réception et le même offset se comporte
de la même façon. On ouvre l’application depuis ce canal. L’écran de départ
affiche la RX, la TX, le CTCSS copiés et le squelch enregistré. On les
garde, ou on les remplace avant de lancer.

## Touches

L’écran d’avant le passage a cinq champs : RX, TX, CTCSS, la durée et le
squelch.

- `*` passe au champ suivant.
- `0`–`9`, sur RX ou TX, remplacent la fréquence. Six chiffres sont des
  kilohertz, comme au clavier principal : `145800` donne 145,800 MHz. Une
  saisie incomplète est abandonnée par `*` ou effacée par EXIT. `000000`
  est ignoré.
- Haut / bas, sur le CTCSS, parcourent OFF puis les 50 tonalités standard de
  67,0 Hz à 254,1 Hz, la même liste que le poste. Le champ s’ouvre sur le
  CTCSS TX du canal, ou sur OFF si ce canal n’a pas de CTCSS (un code DCS
  compris). Maintenir la touche répète le pas.
- Haut / bas, sur la durée, règlent de 1 à 20 minutes. Le défaut est 10.
- Haut / bas, sur le squelch, règlent de 0 à 9. 0 est ouvert. Le champ
  s’ouvre sur le squelch enregistré dans le poste, et le haut-parleur suit
  ce niveau tout de suite, y compris avant MENU. Il n’est pas enregistré.
  L’application a remplacé la boucle principale, donc c’est elle qui ouvre
  le haut-parleur d’après l’indicateur de squelch.
- MENU lance la correction quand les deux fréquences sont présentes.
  Avant cet appui, le poste reste sur la fréquence du canal qu’il avait à
  l’ouverture.
- PTT, pendant le passage, émet sur la montée corrigée avec le CTCSS affiché.
  La fréquence de montée reste celle du moment où le PTT a été enfoncé.
  Le relâcher revient sur la descente corrigée, y compris un pas de kilohertz
  qui est tombé pendant l’émission.
- EXIT efface une fréquence incomplète, puis quitte. Une émission encore en
  cours est coupée d’abord. Le squelch revient avec le canal.

Pendant le passage, l’écran montre le temps depuis MENU (`AOS`), le temps
restant (`EOS`), les fréquences RX et TX corrigées, le CTCSS, le squelch et
les deux décalages en hertz (`R` est ajouté à la descente, `T` à la montée,
donc les signes sont opposés). Haut / bas règlent le squelch directement,
et maintenir la touche répète le pas. `END` signifie que la durée est écoulée : la correction reste
à sa valeur finale jusqu’à EXIT. `DENY` signifie que le poste a refusé
l’émission (`tx_state`).

## Doppler

Le passage est un cosinus. `t` est le temps depuis MENU et `T` la durée :

```text
k(t) = cos(pi * t / T)
décalage = f * 7500 / 299792458 * k(t)
RX = f_rx + décalage(f_rx)
TX = f_tx - décalage(f_tx)
```

`7500` m/s est la vitesse radiale retenue pour un passage en orbite basse.
`k` vaut `+1` à MENU, `0` au milieu et `-1` à la fin : la descente est reçue
plus haut pendant l’approche, puis plus bas. La montée a le signe opposé, et
chaque fréquence porte son propre décalage. La montée 2 m n’est pas corrigée
avec le décalage de la descente 70 cm.

Sur 145,800 MHz, le maximum est d’environ ±3,6 kHz. Sur 436,795 MHz, d’environ
±10,9 kHz. Une erreur d’une minute sur le départ ou la durée déplace le 70 cm
d’environ 1 à 2 kHz, ce qui reste dans un canal FM. Ce n’est pas assez précis
pour la SSB.

Le microcontrôleur n’a pas de division. `299792458 / 7500` est l’entier
`39972`, et le décalage d’une fréquence en pas de 10 Hz est cette fréquence
divisée par `39972`, arrondie, puis multipliée par le cosinus. Le cosinus est
un quadrant dans les assets (`cos(i * pi / 2 / 64)`, Q15, `+1` stocké comme
32767). Le contrôle sur PC est `test/doppler_test.c` : plein décalage au
départ, zéro au milieu, signe opposé à la fin, TX opposée à RX, et le plein
décalage à moins de 20 Hz de `f * 7500 / c`.

Ce décalage, calculé au pas de 10 Hz, est ensuite arrondi au kilohertz le
plus proche avant d’être programmé (500 Hz s’arrondit en s’éloignant de
zéro). On entend chaque réaccord, et le pas de 10 Hz revient assez souvent
pour s’entendre à chaque mise à jour : les registres `0x38` et `0x39` ne sont
donc écrits que lorsque ce kilohertz arrondi change. Le registre `0x30` est
relancé pour prendre en compte le nouveau mot. L’écran garde la fréquence
exacte : les chiffres jusqu’au kilohertz sont en gras, et les deux derniers
(100 Hz et 10 Hz) restent en texte normal, avec les décalages `R` et `T`
exacts, pour contrôler le calcul pendant que le poste est encore sur le
kilohertz précédent. Rien n’est écrit dans la mémoire des canaux. Le PTT
appelle `tx_prepare`, qui charge la montée et la tonalité du canal, puis
l’application réécrit la fréquence et la tonalité : `0x51 = 0` coupe le
CTCSS, et `0x51 = 0x9040` avec le mot de contrôle `0x07` de
`BK4819_SetCTCSSFrequency` sélectionne la tonalité affichée. Le PA n’est
activé qu’ensuite. La montée n’est plus déplacée tant que le PTT reste
enfoncé. Le relâchement appelle `tx_end` (`RADIO_SetupRegisters`), puis la
descente corrigée est réécrite tout de suite, suivie du squelch choisi à
l’écran, parce que `RADIO_SetupRegisters` venait de restaurer celui qui est
enregistré. Le haut-parleur suit ensuite le bit 1 du registre `0x0C` (ouvert
tant qu’un signal tient le squelch). Le niveau 0 laisse le haut-parleur
ouvert.

## En quittant

EXIT restaure le canal ou le VFO parce que l’application n’en prépare pas un
nouveau. Le squelch choisi dans l’application est restauré de la même façon :
seuls les registres de seuil ont été modifiés, et le chargeur reprogramme le
niveau enregistré. Une coupure d’alimentation ne conserve ni les fréquences
modifiées, ni le squelch, ni un passage déjà lancé : l’ouverture suivante
recopie le canal. La largeur du canal et sa puissance sont utilisées telles
quelles.
