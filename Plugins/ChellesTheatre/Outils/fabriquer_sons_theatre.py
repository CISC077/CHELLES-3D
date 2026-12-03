# -*- coding: utf-8 -*-
"""
CHELLES 3D - Fabrique les sons du theatre (aucun son telecharge, aucune marque).
  - Public_Murmure.wav       : le public qui discute avant le spectacle (boucle de 60 s)
  - Applaudissements_1..4    : applaudissements (courts, longs, nourris)
  - TroisCoups.wav           : les "trois coups" frappes sur le plancher avant le lever de rideau
  - Musique/*.wav            : 5 morceaux originaux joues au piano et aux cordes

Le murmure est fabrique a partir des voix des passants (Plugins/ChellesParoles/Voix),
melangees, etouffees et mises dans une salle avec de l'echo.
Usage : python fabriquer_sons_theatre.py <dossier Voix des passants> <dossier de sortie Sons>
Seulement numpy est necessaire.
"""
import os
import sys
import glob
import wave
import numpy as np

RNG = np.random.default_rng(77)


# ------------------------------------------------------------------ outils
def ecrire_wav(chemin, signal, fe):
    os.makedirs(os.path.dirname(chemin), exist_ok=True)
    s = np.asarray(signal, dtype=np.float64)
    # retire le silence de la fin
    seuil = np.max(np.abs(s)) * 0.002
    utiles = np.nonzero(np.abs(s) > seuil)[0]
    if len(utiles):
        s = s[: min(len(s), utiles[-1] + int(0.3 * fe))]
    crete = np.max(np.abs(s)) + 1e-9
    s = s / crete * 0.89
    donnees = (s * 32767).astype("<i2").tobytes()
    with wave.open(chemin, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(fe)
        w.writeframes(donnees)
    print("  ecrit", os.path.basename(chemin), "%.1f s" % (len(s) / fe))


def lire_wav(chemin):
    with wave.open(chemin, "rb") as w:
        n = w.getnframes()
        c = w.getnchannels()
        fe = w.getframerate()
        a = np.frombuffer(w.readframes(n), dtype="<i2").astype(np.float64) / 32768.0
    if c > 1:
        a = a.reshape(-1, c).mean(axis=1)
    return a, fe


def reechantillonner(a, rapport):
    """rapport > 1 = plus aigu et plus court."""
    n = int(len(a) / rapport)
    if n < 2:
        return a
    x = np.arange(n) * rapport
    return np.interp(x, np.arange(len(a)), a)


def filtre_fft(a, fe, bas=None, haut=None, pente=1.0):
    """Passe-bande doux dans le domaine frequentiel."""
    n = len(a)
    f = np.fft.rfftfreq(n, 1.0 / fe)
    spec = np.fft.rfft(a)
    g = np.ones_like(f)
    if haut:
        g *= 1.0 / (1.0 + (f / haut) ** (4 * pente))
    if bas:
        g *= 1.0 / (1.0 + (bas / np.maximum(f, 1e-3)) ** (4 * pente))
    return np.fft.irfft(spec * g, n)


def convolution(a, ir):
    n = len(a) + len(ir) - 1
    taille = 1 << (n - 1).bit_length()
    r = np.fft.irfft(np.fft.rfft(a, taille) * np.fft.rfft(ir, taille), taille)
    return r[:n]


def reponse_salle(fe, duree=1.9, clarte=5200.0):
    """Echo d'une salle de theatre en bois : reflexions precoces + queue qui s'eteint."""
    n = int(duree * fe)
    t = np.arange(n) / fe
    queue = RNG.standard_normal(n) * np.exp(-t * 6.9 / duree)
    queue = filtre_fft(queue, fe, bas=120, haut=clarte)
    ir = np.zeros(n)
    ir[0] = 1.0
    for _ in range(14):
        d = int(RNG.uniform(0.008, 0.075) * fe)
        ir[d] += RNG.uniform(-0.45, 0.45)
    ir += queue * 0.035
    return ir


def mettre_en_salle(a, fe, humide=0.32, duree=1.9):
    ir = reponse_salle(fe, duree)
    mouille = convolution(a, ir)[: len(a)]
    mouille /= np.max(np.abs(mouille)) + 1e-9
    sec = a / (np.max(np.abs(a)) + 1e-9)
    return sec * (1 - humide) + mouille * humide


def boucle_sans_coupure(a, fe, fondu=5.0):
    n = int(fondu * fe)
    debut, fin = a[:n], a[-n:]
    rampe = np.linspace(0, 1, n)
    melange = fin * (1 - rampe) + debut * rampe
    return np.concatenate([melange, a[n:-n]])


# ------------------------------------------------------------------ public
def fabriquer_murmure(dossier_voix, fe=22050, duree=66.0):
    fichiers = sorted(glob.glob(os.path.join(dossier_voix, "*.wav")))
    if not fichiers:
        raise SystemExit("Aucune voix trouvee dans " + dossier_voix)
    voix = []
    for f in fichiers:
        a, fv = lire_wav(f)
        voix.append(reechantillonner(a, fv / fe))
    n = int(duree * fe)
    sortie = np.zeros(n)
    # environ 16 conversations en meme temps, a des distances differentes
    t = 0.0
    while t < duree:
        for _ in range(3):
            a = voix[RNG.integers(len(voix))]
            a = reechantillonner(a, RNG.uniform(0.84, 1.18))
            a = filtre_fft(a, fe, bas=170, haut=RNG.uniform(1500, 2900))
            gain = RNG.uniform(0.12, 0.55)
            debut = int((t + RNG.uniform(0, 1.2)) * fe)
            fin = min(n, debut + len(a))
            if debut < n:
                sortie[debut:fin] += a[: fin - debut] * gain
        t += RNG.uniform(0.35, 0.9)
    # lit de fond tres doux (sieges, froissements)
    fond = filtre_fft(RNG.standard_normal(n), fe, bas=150, haut=900) * 0.02
    sortie = sortie + fond
    sortie = mettre_en_salle(sortie, fe, humide=0.45, duree=2.2)
    # adoucit (moins intelligible, plus "foule")
    sortie = filtre_fft(sortie, fe, bas=110, haut=3200)
    return boucle_sans_coupure(sortie, fe)


def fabriquer_applaudissements(fe, duree, nb, enthousiasme):
    n = int(duree * fe)
    sortie = np.zeros(n)
    claquement_len = int(0.03 * fe)
    tc = np.arange(claquement_len) / fe
    for _ in range(nb):
        cadence = RNG.uniform(3.6, 5.6) * enthousiasme
        couleur_bas = RNG.uniform(500, 1400)
        couleur_haut = couleur_bas * RNG.uniform(1.8, 3.2)
        gain_mains = RNG.uniform(0.3, 1.0)
        bruit = filtre_fft(RNG.standard_normal(claquement_len * 4), fe, bas=couleur_bas, haut=couleur_haut)
        t = RNG.uniform(0.0, 1.0)  # chacun commence un peu apres l'autre
        arret = duree - RNG.uniform(0.2, 2.2)
        while t < arret:
            i = int(t * fe)
            k = RNG.integers(0, claquement_len * 3)
            c = bruit[k: k + claquement_len] * np.exp(-tc * RNG.uniform(140, 260))
            fin = min(n, i + claquement_len)
            sortie[i:fin] += c[: fin - i] * gain_mains * RNG.uniform(0.6, 1.0)
            t += 1.0 / cadence * RNG.uniform(0.85, 1.15)
    # enveloppe : monte, tient, retombe
    t = np.arange(n) / fe
    env = np.clip(t / 0.9, 0, 1) * np.clip((duree - t) / 2.2, 0, 1) ** 0.7
    sortie *= 0.35 + 0.65 * env
    return mettre_en_salle(sortie, fe, humide=0.38, duree=2.0)


def fabriquer_trois_coups(fe=32000):
    """Le brigadier : une serie de coups rapides puis trois coups lents et forts."""
    instants = [0.0]
    for i in range(10):
        instants.append(instants[-1] + 0.13 - i * 0.004)
    dernier = instants[-1] + 1.4
    forts = [dernier, dernier + 1.25, dernier + 2.5]
    duree = forts[-1] + 2.6
    n = int(duree * fe)
    sortie = np.zeros(n)
    longueur = int(0.25 * fe)
    t = np.arange(longueur) / fe

    def coup(force):
        corps = np.sin(2 * np.pi * 95 * t) * np.exp(-t * 28) + 0.6 * np.sin(2 * np.pi * 183 * t) * np.exp(-t * 40)
        choc = filtre_fft(RNG.standard_normal(longueur), fe, bas=300, haut=3500) * np.exp(-t * 160)
        return (corps + 0.8 * choc) * force

    for x in instants:
        i = int(x * fe)
        sortie[i:i + longueur] += coup(0.35)[: n - i]
    for x in forts:
        i = int(x * fe)
        sortie[i:i + longueur] += coup(1.0)[: n - i]
    return mettre_en_salle(sortie, fe, humide=0.4, duree=2.2)


# ------------------------------------------------------------------ musique
NOTES = {"C": 0, "C#": 1, "Db": 1, "D": 2, "D#": 3, "Eb": 3, "E": 4, "F": 5, "F#": 6, "Gb": 6,
         "G": 7, "G#": 8, "Ab": 8, "A": 9, "A#": 10, "Bb": 10, "B": 11}
QUALITES = {"": [0, 4, 7], "m": [0, 3, 7], "7": [0, 4, 7, 10], "m7": [0, 3, 7, 10],
            "maj7": [0, 4, 7, 11], "dim": [0, 3, 6], "sus4": [0, 5, 7], "6": [0, 4, 7, 9]}


def accord(nom):
    racine = nom[:2] if len(nom) > 1 and nom[1] in "#b" else nom[:1]
    return NOTES[racine], QUALITES[nom[len(racine):]]


def freq(midi):
    return 440.0 * 2 ** ((midi - 69) / 12.0)


class Orchestre:
    def __init__(self, fe, duree):
        self.fe = fe
        self.piste = np.zeros(int((duree + 4) * fe))

    def _poser(self, debut, son):
        i = int(debut * self.fe)
        fin = min(len(self.piste), i + len(son))
        if i < fin:
            self.piste[i:fin] += son[: fin - i]

    def piano(self, debut, midi, duree, force=0.5):
        fe = self.fe
        f0 = freq(midi)
        tenue = duree + 0.9
        t = np.arange(int(tenue * fe)) / fe
        son = np.zeros_like(t)
        decroissance = 1.2 + midi / 30.0
        for h in range(1, 9):
            fh = f0 * h * np.sqrt(1 + 0.0004 * h * h)
            if fh > fe / 2.2:
                break
            amp = (1.0 / h ** 1.15) * (1.0 if h < 3 else 0.7)
            son += amp * np.sin(2 * np.pi * fh * t + RNG.uniform(0, 6.28)) * np.exp(-t * decroissance * (1 + 0.45 * h))
        attaque = np.clip(t / 0.004, 0, 1)
        relache = np.clip((tenue - t) / 0.35, 0, 1)
        marteau = RNG.standard_normal(len(t)) * np.exp(-t * 400) * 0.08
        self._poser(debut, (son * attaque * relache + marteau) * force)

    def cordes(self, debut, midis, duree, force=0.12):
        fe = self.fe
        t = np.arange(int((duree + 0.6) * fe)) / fe
        son = np.zeros_like(t)
        for m in midis:
            for desaccord in (-0.18, 0.0, 0.21):
                f = freq(m) * 2 ** (desaccord / 12.0 / 4)
                vibrato = 1 + 0.004 * np.sin(2 * np.pi * 5.2 * t + RNG.uniform(0, 6))
                phase = 2 * np.pi * np.cumsum(f * vibrato) / fe
                # dent de scie douce (6 harmoniques)
                for h in range(1, 7):
                    son += np.sin(h * phase) / h ** 1.6
        env = np.clip(t / 0.35, 0, 1) * np.clip((duree + 0.6 - t) / 0.6, 0, 1)
        self._poser(debut, son * env * force / max(1, len(midis)))

    def pizz(self, debut, midi, force=0.3):
        fe = self.fe
        t = np.arange(int(0.6 * fe)) / fe
        f = freq(midi)
        son = (np.sin(2 * np.pi * f * t) + 0.4 * np.sin(4 * np.pi * f * t)) * np.exp(-t * 9)
        self._poser(debut, son * force)

    def mixer(self):
        a = filtre_fft(self.piste, self.fe, bas=45, haut=9000)
        a = mettre_en_salle(a, self.fe, humide=0.28, duree=2.3)
        # compression douce : le piano s'entend mieux de loin
        a = a / (np.max(np.abs(a)) + 1e-9)
        return np.tanh(2.2 * a) / np.tanh(2.2)


def melodie_sur_accords(grille, temps_par_accord, base, rng, pas_par_temps=1, saut_max=4):
    """Melodie simple : notes de l'accord sur les temps forts, notes de passage entre."""
    gamme = sorted(set((r + i) % 12 for r, q in map(accord, grille) for i in q))
    notes = []
    courant = base
    for nom in grille:
        r, q = accord(nom)
        tons = [(r + i) % 12 for i in q]
        for k in range(temps_par_accord * pas_par_temps):
            fort = (k % pas_par_temps == 0)
            candidats = [m for m in range(base - 5, base + 14)
                         if (m % 12 in tons if fort else m % 12 in gamme) and abs(m - courant) <= saut_max]
            if not candidats:
                candidats = [m for m in range(base - 5, base + 14) if m % 12 in tons]
            poids = np.array([1.0 / (1 + abs(m - courant)) for m in candidats])
            courant = int(rng.choice(candidats, p=poids / poids.sum()))
            notes.append(courant)
    return notes


def valse(fe):
    rng = np.random.default_rng(1)
    grille_a = ["Dm", "Dm", "A7", "A7", "A7", "A7", "Dm", "Dm", "Gm", "Gm", "Dm", "Dm", "E7", "E7", "A7", "A7"]
    grille_b = ["F", "F", "C7", "C7", "C7", "C7", "F", "F", "Bb", "Bb", "F", "F", "Gm", "A7", "Dm", "Dm"]
    forme = [grille_a, grille_a, grille_b, grille_a]
    tempo = 0.42  # secondes par temps (3 temps par mesure)
    duree = sum(len(g) for g in forme) * 3 * tempo + 2
    o = Orchestre(fe, duree)
    t = 0.5
    motifs = {}
    for idx, g in enumerate(forme):
        cle = id(g)
        if cle not in motifs:
            motifs[cle] = melodie_sur_accords(g, 3, 74, rng)
        mel = motifs[cle]
        for m, nom in enumerate(g):
            r, q = accord(nom)
            basse = 38 + (r - 2) % 12
            o.piano(t, basse, tempo * 1.2, 0.55)
            for b in (1, 2):
                o.piano(t + b * tempo, 50 + r % 12 + q[1], tempo * 0.6, 0.22)
                o.piano(t + b * tempo, 50 + r % 12 + q[2], tempo * 0.6, 0.2)
            if idx >= 1:
                o.cordes(t, [62 + (r - 2) % 12 + q[1] - 12, 62 + (r - 2) % 12 + q[2] - 12], tempo * 3, 0.06)
            for k in range(3):
                nt = mel[m * 3 + k]
                if k == 0 or rng.random() < 0.75:
                    o.piano(t + k * tempo, nt, tempo * (1.6 if k == 0 else 0.9), 0.45 if k == 0 else 0.32)
            t += 3 * tempo
    o.piano(t, 50, 2.5, 0.5); o.piano(t, 57, 2.5, 0.4); o.piano(t, 62, 2.5, 0.4); o.piano(t, 65, 2.5, 0.35)
    return o.mixer()


def galop(fe):
    rng = np.random.default_rng(2)
    grille = ["C", "C", "G7", "G7", "G7", "G7", "C", "C", "F", "C", "G7", "C", "F", "C", "G7", "C"]
    grille_b = ["Am", "Am", "E7", "E7", "E7", "E7", "Am", "Am", "Dm", "Am", "E7", "Am", "F", "C", "G7", "C"]
    forme = [grille, grille, grille_b, grille, grille]
    tempo = 0.19  # croche
    duree = sum(len(g) for g in forme) * 4 * tempo + 2
    o = Orchestre(fe, duree)
    t = 0.4
    melodies = {}
    for idx, g in enumerate(forme):
        cle = id(g)
        if cle not in melodies:
            melodies[cle] = melodie_sur_accords(g, 2, 76, rng, pas_par_temps=2, saut_max=5)
        mel = melodies[cle]
        for m, nom in enumerate(g):
            r, q = accord(nom)
            for k in range(4):
                if k % 2 == 0:
                    o.piano(t + k * tempo, 36 + r % 12 + (7 if k == 2 else 0), tempo, 0.5)
                    o.pizz(t + k * tempo, 48 + r % 12, 0.18)
                else:
                    for i in q[:3]:
                        o.piano(t + k * tempo, 55 + (r + i - 7) % 12, tempo * 0.5, 0.16)
                nt = mel[m * 4 + k]
                o.piano(t + k * tempo, nt, tempo * 0.9, 0.42 if k % 2 == 0 else 0.32)
                if idx == 4:
                    o.piano(t + k * tempo, nt + 12, tempo * 0.9, 0.18)
            t += 4 * tempo
    for k in range(3):
        o.piano(t + k * 0.22, 48, 0.2, 0.6); o.piano(t + k * 0.22, 72, 0.2, 0.5)
    o.piano(t + 0.8, 36, 2.0, 0.7); o.piano(t + 0.8, 60, 2.0, 0.6); o.piano(t + 0.8, 64, 2.0, 0.5); o.piano(t + 0.8, 67, 2.0, 0.5)
    return o.mixer()


def nocturne(fe):
    rng = np.random.default_rng(3)
    grille = ["Am", "Am", "F", "F", "C", "C", "E7", "E7", "Am", "Am", "Dm", "Dm", "F", "E7", "Am", "Am",
              "F", "G", "C", "Am", "Dm", "E7", "Am", "Am"]
    tempo = 0.62  # noire
    duree = len(grille) * 2 * 4 * tempo * 0.5 * 2 + 3
    o = Orchestre(fe, duree)
    t = 0.6
    mel = melodie_sur_accords(grille + grille, 2, 72, rng, pas_par_temps=1, saut_max=3)
    i_mel = 0
    for tour in range(2):
        for nom in grille:
            r, q = accord(nom)
            racine = 45 + (r - 9) % 12
            motif = [racine, racine + 7, racine + 12 + q[1], racine + 12 + q[2] - 0, racine + 12 + q[1], racine + 7]
            for k in range(6):
                o.piano(t + k * tempo / 1.5, motif[k], tempo * 1.3, 0.24 if k else 0.38)
            o.cordes(t, [racine + 12, racine + 19], tempo * 4, 0.05 if tour == 0 else 0.08)
            for k in range(2):
                o.piano(t + k * tempo * 2, mel[i_mel], tempo * 2.2, 0.4)
                i_mel += 1
            t += 4 * tempo
    o.piano(t, 33, 4, 0.5); o.piano(t, 57, 4, 0.35); o.piano(t, 60, 4, 0.3); o.piano(t, 64, 4, 0.3)
    return o.mixer()


def marche(fe):
    rng = np.random.default_rng(4)
    grille = ["Bb", "Bb", "F7", "Bb", "Eb", "Bb", "C7", "F7", "Bb", "Bb", "F7", "Bb", "Eb", "Bb", "F7", "Bb"]
    grille_b = ["Gm", "Gm", "D7", "Gm", "Cm", "Gm", "D7", "D7", "Eb", "Bb", "Cm", "F7", "Eb", "Bb", "F7", "Bb"]
    forme = [grille, grille_b, grille, grille]
    tempo = 0.34  # noire, 4 temps
    duree = sum(len(g) for g in forme) * 4 * tempo + 2
    o = Orchestre(fe, duree)
    t = 0.5
    melodies = {}
    for idx, g in enumerate(forme):
        cle = id(g)
        if cle not in melodies:
            melodies[cle] = melodie_sur_accords(g, 4, 70, rng, saut_max=4)
        mel = melodies[cle]
        for m, nom in enumerate(g):
            r, q = accord(nom)
            for k in range(4):
                if k in (0, 2):
                    o.piano(t + k * tempo, 34 + (r - 10) % 12 + (0 if k == 0 else 7), tempo * 0.9, 0.5)
                else:
                    for i in q[:3]:
                        o.piano(t + k * tempo, 53 + (r + i - 5) % 12, tempo * 0.4, 0.15)
                nt = mel[m * 4 + k]
                if k != 3 or rng.random() < 0.6:
                    o.piano(t + k * tempo, nt, tempo * 0.95, 0.42)
            o.cordes(t, [58 + (r - 10) % 12, 58 + (r - 10) % 12 + q[1]], tempo * 4, 0.07 if idx else 0.04)
            t += 4 * tempo
    o.piano(t, 34, 2.5, 0.6); o.piano(t, 58, 2.5, 0.5); o.piano(t, 62, 2.5, 0.45); o.piano(t, 65, 2.5, 0.45)
    return o.mixer()


def arpeges(fe):
    grille = ["C", "Dm7", "G7", "C", "Am", "D7", "G", "Cmaj7", "Am7", "D7", "G", "Gmaj7", "Em", "A7", "Dm", "Dm7",
              "G7", "C", "F", "Fmaj7", "Dm7", "G7", "C", "C", "F", "G7", "Em", "Am", "Dm7", "G7", "C", "C"]
    tempo = 0.16  # double croche
    duree = len(grille) * 16 * tempo + 4
    o = Orchestre(fe, duree)
    t = 0.5
    for nom in grille:
        r, q = accord(nom)
        basse = 48 + r % 12
        if basse > 53:
            basse -= 12
        tons = [basse, basse + 7 if len(q) < 4 else basse + q[3] - 12 + 12, basse + 12 + q[1], basse + 12 + q[2], basse + 24]
        tons = sorted(set(tons))[:5]
        while len(tons) < 5:
            tons.append(tons[-1] + 5)
        motif = [tons[0], tons[1], tons[2], tons[3], tons[4], tons[2], tons[3], tons[4]]
        for rep in range(2):
            for k, m in enumerate(motif):
                o.piano(t + (rep * 8 + k) * tempo, m, tempo * (8 if k == 0 else 4 if k == 1 else 1.2), 0.32 if k > 1 else 0.36)
        t += 16 * tempo
    o.piano(t, 36, 4, 0.5); o.piano(t, 48, 4, 0.4); o.piano(t, 64, 4, 0.35); o.piano(t, 67, 4, 0.3); o.piano(t, 72, 4, 0.3)
    return o.mixer()


# ------------------------------------------------------------------ principal
def main():
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(1)
    dossier_voix, sortie = sys.argv[1], sys.argv[2]
    print("Public qui murmure...")
    ecrire_wav(os.path.join(sortie, "Public_Murmure.wav"), fabriquer_murmure(dossier_voix), 22050)
    print("Applaudissements...")
    reglages = [(7.0, 45, 1.0), (11.0, 70, 1.15), (5.0, 25, 0.95), (15.0, 90, 1.25)]
    for i, (d, nb, enth) in enumerate(reglages, 1):
        ecrire_wav(os.path.join(sortie, "Applaudissements_%d.wav" % i), fabriquer_applaudissements(22050, d, nb, enth), 22050)
    print("Les trois coups...")
    ecrire_wav(os.path.join(sortie, "TroisCoups.wav"), fabriquer_trois_coups(), 32000)
    print("Musique (5 morceaux)...")
    fe = 32000
    for nom, f in [("1_Valse_du_Rideau", valse), ("2_Galop_de_Chelles", galop), ("3_Nocturne_de_la_Marne", nocturne),
                   ("4_Entree_des_Artistes", marche), ("5_Arpeges_du_Soir", arpeges)]:
        ecrire_wav(os.path.join(sortie, "Musique", nom + ".wav"), f(fe), fe)
    print("Termine.")


if __name__ == "__main__":
    main()
