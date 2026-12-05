# -*- coding: utf-8 -*-
"""
CHELLES 3D - Fabrique les musiques de Noel du jeu (05/12/2026).
Aucun son telecharge, aucun enregistrement d'artiste : les morceaux sont JOUES par ce script
(boite a musique, cloches, nappe de cordes, basse, grelots) sur des airs traditionnels du
DOMAINE PUBLIC (compositions de plus de 150 ans, sans auteur vivant) :
  - Noel_1_Grelots_de_Chelles.wav  : Jingle Bells (J. Pierpont, 1857)
  - Noel_2_Joyeux_Noel.wav         : We Wish You a Merry Christmas (chant traditionnel anglais)
  - Noel_3_Douce_Nuit.wav          : Douce nuit / Stille Nacht (F. Gruber, 1818)
  - Noel_4_Houx_et_Guirlandes.wav  : Deck the Halls (air traditionnel gallois)
  - Grelots_Traineau.wav           : boucle de grelots du traineau (3,2 s)
=> libres de droits : on peut les mettre dans le jeu, sur YouTube, TikTok, etc.

Usage : python fabriquer_musiques_noel.py <dossier de sortie>
Seulement numpy est necessaire.
"""
import os
import sys
import wave

import numpy as np

FE = 32000
RNG = np.random.default_rng(1225)

NOTES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(nom):
    """'F#4' -> 66, 'Bb4' -> 70"""
    lettre = nom[0]
    reste = nom[1:]
    alt = 0
    while reste and reste[0] in "#b":
        alt += 1 if reste[0] == "#" else -1
        reste = reste[1:]
    return 12 * (int(reste) + 1) + NOTES[lettre] + alt


def freq(m):
    return 440.0 * 2 ** ((m - 69) / 12.0)


ACCORDS = {
    "C": ["C3", "E3", "G3"], "C7": ["C3", "E3", "G3", "Bb3"], "D": ["D3", "F#3", "A3"], "D7": ["D3", "F#3", "A3", "C4"],
    "Dm": ["D3", "F3", "A3"], "E": ["E3", "G#3", "B3"], "Em": ["E3", "G3", "B3"], "F": ["F3", "A3", "C4"],
    "G": ["G2", "B2", "D3"], "G7": ["G2", "B2", "D3", "F3"], "A": ["A2", "C#3", "E3"], "Am": ["A2", "C3", "E3"],
    "B": ["B2", "D#3", "F#3"], "Bb": ["Bb2", "D3", "F3"],
}


# ------------------------------------------------------------------ instruments
def enveloppe(n, attaque, chute):
    t = np.arange(n) / FE
    env = np.exp(-t / chute)
    a = max(1, int(attaque * FE))
    env[:a] *= np.linspace(0, 1, a)
    return env


def boite_a_musique(f, duree, volume=1.0):
    n = int((duree + 1.6) * FE)
    t = np.arange(n) / FE
    s = (np.sin(2 * np.pi * f * t) + 0.45 * np.sin(2 * np.pi * 2.0 * f * t)
         + 0.18 * np.sin(2 * np.pi * 3.01 * f * t) + 0.08 * np.sin(2 * np.pi * 4.2 * f * t))
    return volume * s * enveloppe(n, 0.004, 0.55)


def cloche(f, duree, volume=1.0):
    n = int((duree + 2.5) * FE)
    t = np.arange(n) / FE
    parts = [(1.0, 1.0, 1.4), (2.76, 0.5, 0.8), (5.4, 0.25, 0.4), (8.93, 0.12, 0.25)]
    s = np.zeros(n)
    for r, a, d in parts:
        s += a * np.sin(2 * np.pi * f * r * t) * np.exp(-t / d)
    a = int(0.003 * FE)
    s[:a] *= np.linspace(0, 1, a)
    return volume * s


def nappe(fs, duree, volume=1.0):
    n = int((duree + 0.6) * FE)
    t = np.arange(n) / FE
    s = np.zeros(n)
    for f in fs:
        vib = 1 + 0.003 * np.sin(2 * np.pi * 5.2 * t + RNG.uniform(0, 6))
        s += np.sin(2 * np.pi * f * t * vib) + 0.25 * np.sin(2 * np.pi * 2 * f * t) + 0.1 * np.sin(2 * np.pi * 3 * f * t)
    env = np.ones(n)
    a = int(0.12 * FE)
    r = int(0.5 * FE)
    env[:a] = np.linspace(0, 1, a)
    env[-r:] = np.linspace(1, 0, r)
    return volume * s * env / max(1, len(fs))


def basse(f, duree, volume=1.0):
    n = int((duree + 0.4) * FE)
    t = np.arange(n) / FE
    s = np.sin(2 * np.pi * f * t) + 0.3 * np.sin(2 * np.pi * 2 * f * t)
    return volume * s * enveloppe(n, 0.006, 0.45)


def grelot(volume=1.0, longueur=0.12):
    """un coup de grelots : petites cloches aigues + souffle metallique"""
    n = int(longueur * FE * 2.5)
    t = np.arange(n) / FE
    s = np.zeros(n)
    for _ in range(7):
        f = RNG.uniform(2600, 7200)
        retard = RNG.uniform(0, 0.025)
        k = int(retard * FE)
        tt = t[: n - k]
        s[k:] += RNG.uniform(0.4, 1.0) * np.sin(2 * np.pi * f * tt + RNG.uniform(0, 6)) * np.exp(-tt / RNG.uniform(0.03, 0.08))
    bruit = RNG.normal(0, 1, n)
    bruit = np.diff(np.concatenate([[0], bruit]))  # aigu
    s += 0.35 * bruit * np.exp(-t / 0.04)
    a = int(0.002 * FE)
    s[:a] *= np.linspace(0, 1, a)
    return volume * s * 0.25


def poser(piste, son, debut):
    i = int(debut * FE)
    if i < 0:
        son = son[-i:]
        i = 0
    if i >= len(piste):
        return
    fin = min(len(piste), i + len(son))
    piste[i:fin] += son[: fin - i]


def echo_salle(s, force=0.25):
    sortie = s.copy()
    for retard, gain in [(0.029, 0.5), (0.037, 0.45), (0.041, 0.4), (0.053, 0.35)]:
        d = int(retard * FE)
        tampon = np.zeros(len(s))
        for k in range(1, 12):
            if d * k >= len(s):
                break
            tampon[d * k:] += s[: len(s) - d * k] * (gain ** k)
        sortie += force * tampon * 0.35
    return sortie


# ------------------------------------------------------------------ partitions (note, duree en temps)
JINGLE_COUPLET = [
    ("G4", 1), ("E5", 1), ("D5", 1), ("C5", 1), ("G4", 3), ("G4", .5), ("G4", .5),
    ("G4", 1), ("E5", 1), ("D5", 1), ("C5", 1), ("A4", 4),
    ("A4", 1), ("F5", 1), ("E5", 1), ("D5", 1), ("B4", 4),
    ("G5", 1), ("G5", 1), ("F5", 1), ("D5", 1), ("E5", 4),
    ("G4", 1), ("E5", 1), ("D5", 1), ("C5", 1), ("G4", 4),
    ("G4", 1), ("E5", 1), ("D5", 1), ("C5", 1), ("A4", 3), ("A4", 1),
    ("A4", 1), ("F5", 1), ("E5", 1), ("D5", 1), ("G5", 1), ("G5", 1), ("G5", 1), ("G5", 1),
    ("A5", 1), ("G5", 1), ("F5", 1), ("D5", 1), ("C5", 2), ("G5", 2),
]
JINGLE_COUPLET_ACC = ["C", "C", "C", "F", "Dm", "G", "G", "C", "C", "C", "C", "F", "Dm", "G", "G7", "C"]
JINGLE_REFRAIN = [
    ("E5", 1), ("E5", 1), ("E5", 2), ("E5", 1), ("E5", 1), ("E5", 2), ("E5", 1), ("G5", 1), ("C5", 1.5), ("D5", .5), ("E5", 4),
    ("F5", 1), ("F5", 1), ("F5", 1.5), ("F5", .5), ("F5", 1), ("E5", 1), ("E5", 1), ("E5", .5), ("E5", .5),
    ("E5", 1), ("D5", 1), ("D5", 1), ("E5", 1), ("D5", 2), ("G5", 2),
    ("E5", 1), ("E5", 1), ("E5", 2), ("E5", 1), ("E5", 1), ("E5", 2), ("E5", 1), ("G5", 1), ("C5", 1.5), ("D5", .5), ("E5", 4),
    ("F5", 1), ("F5", 1), ("F5", 1.5), ("F5", .5), ("F5", 1), ("E5", 1), ("E5", 1), ("E5", .5), ("E5", .5),
    ("G5", 1), ("G5", 1), ("F5", 1), ("D5", 1), ("C5", 4),
]
JINGLE_REFRAIN_ACC = ["C", "C", "C", "C", "F", "C", "D7", "G", "C", "C", "C", "C", "F", "C", "G7", "C"]

SOUHAITS_COUPLET = [
    ("R", 2), ("D4", 1),
    ("G4", 1), ("G4", .5), ("A4", .5), ("G4", .5), ("F#4", .5), ("E4", 1), ("E4", 1), ("E4", 1),
    ("A4", 1), ("A4", .5), ("B4", .5), ("A4", .5), ("G4", .5), ("F#4", 1), ("D4", 1), ("D4", 1),
    ("B4", 1), ("B4", .5), ("C5", .5), ("B4", .5), ("A4", .5), ("G4", 1), ("E4", 1), ("D4", .5), ("D4", .5),
    ("E4", 1), ("A4", 1), ("F#4", 1), ("G4", 2), ("D4", 1),
]
SOUHAITS_COUPLET_ACC = ["G", "G", "C", "A", "D", "B", "Em", "D7", "G"]
SOUHAITS_REFRAIN = [
    ("G4", 1), ("G4", 1), ("G4", 1), ("F#4", 2), ("F#4", 1), ("G4", 1), ("F#4", 1), ("E4", 1), ("D4", 2), ("A4", 1),
    ("B4", 1), ("A4", .5), ("A4", .5), ("G4", .5), ("G4", .5), ("D5", 1), ("D4", 1), ("D4", .5), ("D4", .5),
    ("E4", 1), ("A4", 1), ("F#4", 1), ("G4", 3),
]
SOUHAITS_REFRAIN_ACC = ["G", "D", "Em", "D", "G", "D", "D7", "G"]

DOUCE_NUIT = [
    ("G4", 3), ("A4", 1), ("G4", 2), ("E4", 6), ("G4", 3), ("A4", 1), ("G4", 2), ("E4", 6),
    ("D5", 4), ("D5", 2), ("B4", 6), ("C5", 4), ("C5", 2), ("G4", 6),
    ("A4", 4), ("A4", 2), ("C5", 3), ("B4", 1), ("A4", 2), ("G4", 3), ("A4", 1), ("G4", 2), ("E4", 6),
    ("A4", 4), ("A4", 2), ("C5", 3), ("B4", 1), ("A4", 2), ("G4", 3), ("A4", 1), ("G4", 2), ("E4", 6),
    ("D5", 4), ("D5", 2), ("F5", 3), ("D5", 1), ("B4", 2), ("C5", 6), ("E5", 6),
    ("C5", 3), ("G4", 1), ("E4", 2), ("G4", 3), ("F4", 1), ("D4", 2), ("C4", 6), ("R", 6),
]
DOUCE_NUIT_ACC = ["C", "C", "C", "C", "G", "G", "C", "C", "F", "F", "C", "C", "F", "F", "C", "C",
                  "G", "G", "C", "C", "C", "G", "C", "C"]

HOUX_A = [("C5", 1.5), ("Bb4", .5), ("A4", 1), ("G4", 1), ("F4", 1), ("G4", 1), ("A4", 1), ("F4", 1),
          ("G4", .5), ("A4", .5), ("Bb4", .5), ("G4", .5), ("A4", 1.5), ("G4", .5), ("F4", 1), ("E4", 1), ("F4", 2)]
HOUX_A_ACC = ["F", "F", "C7", "F"]
HOUX_B = [("G4", 1.5), ("A4", .5), ("Bb4", 1), ("G4", 1), ("A4", 1.5), ("Bb4", .5), ("C5", 1), ("G4", 1),
          ("A4", .5), ("B4", .5), ("C5", 1), ("D5", .5), ("E5", .5), ("F5", 1), ("E5", 1), ("D5", 1), ("C5", 2)]
HOUX_B_ACC = ["C7", "F", "C", "C"]
HOUX_FIN = [("C5", 1.5), ("Bb4", .5), ("A4", 1), ("G4", 1), ("F4", 1), ("G4", 1), ("A4", 1), ("F4", 1),
            ("D5", .5), ("D5", .5), ("D5", .5), ("D5", .5), ("C5", 1.5), ("Bb4", .5), ("A4", 1), ("G4", 1), ("F4", 2)]
HOUX_FIN_ACC = ["F", "F", "Bb", "F"]


# ------------------------------------------------------------------ jouer une partition
class Morceau:
    def __init__(self, tempo, temps_par_mesure, duree_max):
        self.noire = 60.0 / tempo
        self.mesure = temps_par_mesure
        self.piste = np.zeros(int(duree_max * FE))
        self.t = 0.0  # en temps

    def secondes(self, temps):
        return temps * self.noire

    def melodie(self, notes, transpose=0, instrument="boite", volume=1.0, doublure=False):
        t = self.t
        for nom, d in notes:
            if nom != "R":
                m = midi(nom) + transpose
                f = freq(m)
                debut = self.secondes(t)
                if instrument == "boite":
                    poser(self.piste, boite_a_musique(f, self.secondes(d), 0.55 * volume), debut)
                else:
                    poser(self.piste, cloche(f, self.secondes(d), 0.5 * volume), debut)
                if doublure:
                    poser(self.piste, cloche(f * 2, self.secondes(d), 0.16 * volume), debut)
            t += d
        return t - self.t

    def accompagnement(self, accords, depart=0.0, grelots=False, basse_on=True, volume=1.0):
        t = self.t + depart
        for nom in accords:
            fs = [freq(midi(n) + 12) for n in ACCORDS[nom]]
            duree = self.secondes(self.mesure)
            debut = self.secondes(t)
            poser(self.piste, nappe(fs, duree, 0.2 * volume), debut)
            if basse_on:
                racine = freq(midi(ACCORDS[nom][0]) - 12)
                quinte = freq(midi(ACCORDS[nom][0]) - 5)
                poser(self.piste, basse(racine, self.secondes(1), 0.5 * volume), debut)
                if self.mesure >= 4:
                    poser(self.piste, basse(quinte, self.secondes(1), 0.4 * volume), debut + self.secondes(2))
                elif self.mesure == 3:
                    poser(self.piste, basse(quinte, self.secondes(1), 0.25 * volume), debut + self.secondes(1))
                    poser(self.piste, basse(quinte, self.secondes(1), 0.25 * volume), debut + self.secondes(2))
            if grelots:
                for k in range(int(self.mesure * 2)):
                    fort = 1.0 if k % 2 == 0 else 0.55
                    poser(self.piste, grelot(fort * volume), debut + self.secondes(k * 0.5))
            t += self.mesure

    def avancer(self, temps):
        self.t += temps

    def fin(self, chemin):
        s = self.piste[: int(self.secondes(self.t + 2) * FE)]
        s = echo_salle(s, 0.3)
        ecrire_wav(chemin, s)


def ecrire_wav(chemin, signal):
    os.makedirs(os.path.dirname(chemin) or ".", exist_ok=True)
    s = np.asarray(signal, dtype=np.float64)
    seuil = np.max(np.abs(s)) * 0.002
    utiles = np.nonzero(np.abs(s) > seuil)[0]
    if len(utiles):
        s = s[: min(len(s), utiles[-1] + int(0.4 * FE))]
    s = s / (np.max(np.abs(s)) + 1e-9) * 0.89
    # fondu de sortie
    f = min(len(s), int(1.5 * FE))
    s[-f:] *= np.linspace(1, 0, f)
    with wave.open(chemin, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(FE)
        w.writeframes((s * 32767).astype("<i2").tobytes())
    print("  ecrit %-34s %5.1f s" % (os.path.basename(chemin), len(s) / FE))


def duree_notes(notes):
    return sum(d for _, d in notes)


def jingle(dossier):
    m = Morceau(tempo=132, temps_par_mesure=4, duree_max=200)
    # intro : 2 mesures de grelots seuls
    m.accompagnement(["C", "G7"], grelots=True, basse_on=False, volume=0.8)
    m.avancer(8)
    for tour in range(2):
        m.accompagnement(JINGLE_COUPLET_ACC, grelots=True)
        m.avancer(m.melodie(JINGLE_COUPLET, 0, "boite", 1.0, doublure=(tour == 1)))
        for r in range(2):
            m.accompagnement(JINGLE_REFRAIN_ACC, grelots=True)
            m.avancer(m.melodie(JINGLE_REFRAIN, 12 if r == 1 else 0, "cloche" if r == 1 else "boite", 1.0, doublure=True))
    m.accompagnement(["C"], grelots=True)
    poser(m.piste, cloche(freq(midi("C6")), 2.0, 0.6), m.secondes(m.t))
    m.avancer(4)
    m.fin(os.path.join(dossier, "Noel_1_Grelots_de_Chelles.wav"))


def souhaits(dossier):
    m = Morceau(tempo=150, temps_par_mesure=3, duree_max=200)
    for tour in range(3):
        tr = 12 if tour == 2 else 12
        m.accompagnement(SOUHAITS_COUPLET_ACC, depart=0, grelots=(tour > 0))
        m.avancer(m.melodie(SOUHAITS_COUPLET, tr, "boite" if tour != 1 else "cloche", 1.0, doublure=(tour == 2)))
        m.accompagnement(SOUHAITS_REFRAIN_ACC, grelots=(tour > 0))
        m.avancer(m.melodie(SOUHAITS_REFRAIN, tr, "boite", 1.0, doublure=(tour > 0)))
    m.fin(os.path.join(dossier, "Noel_2_Joyeux_Noel.wav"))


def douce_nuit(dossier):
    # en croches : 6 croches par mesure, tempo en croches par minute
    m = Morceau(tempo=170, temps_par_mesure=6, duree_max=220)
    for tour in range(2):
        m.accompagnement(DOUCE_NUIT_ACC, basse_on=True, volume=0.9)
        m.avancer(m.melodie(DOUCE_NUIT, 12 if tour == 0 else 24, "boite" if tour == 0 else "cloche", 0.9, doublure=False))
    m.fin(os.path.join(dossier, "Noel_3_Douce_Nuit.wav"))


def houx(dossier):
    m = Morceau(tempo=138, temps_par_mesure=4, duree_max=200)
    for tour in range(2):
        for partie, acc, tr in [(HOUX_A, HOUX_A_ACC, 12), (HOUX_A, HOUX_A_ACC, 12), (HOUX_B, HOUX_B_ACC, 12), (HOUX_FIN, HOUX_FIN_ACC, 12)]:
            m.accompagnement(acc, grelots=(tour == 1))
            m.avancer(m.melodie(partie, tr, "boite" if tour == 0 else "cloche", 1.0, doublure=(tour == 1)))
    m.fin(os.path.join(dossier, "Noel_4_Houx_et_Guirlandes.wav"))


def grelots_traineau(dossier):
    """boucle de 3,2 s (2 mesures a 150) : les grelots secoues au galop des rennes"""
    duree = 3.2
    n = int(duree * FE)
    s = np.zeros(n + FE)
    noire = 60.0 / 150
    k = 0
    t = 0.0
    while t < duree - 0.01:
        fort = [1.0, 0.45, 0.75, 0.45][k % 4]
        poser(s, grelot(fort, 0.1), t + RNG.uniform(-0.008, 0.008))
        t += noire / 2
        k += 1
    boucle = s[:n].copy()
    boucle[: len(s) - n] += s[n:]  # la fin revient au debut : boucle sans coupure
    boucle = boucle / (np.max(np.abs(boucle)) + 1e-9) * 0.85
    chemin = os.path.join(dossier, "Grelots_Traineau.wav")
    with wave.open(chemin, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(FE)
        w.writeframes((boucle * 32767).astype("<i2").tobytes())
    print("  ecrit %-34s %5.1f s (boucle)" % (os.path.basename(chemin), duree))


if __name__ == "__main__":
    dossier = sys.argv[1] if len(sys.argv) > 1 else "Musiques"
    print("Fabrication des musiques de Noel dans", dossier)
    jingle(dossier)
    souhaits(dossier)
    douce_nuit(dossier)
    houx(dossier)
    grelots_traineau(dossier)
    print("Termine.")
