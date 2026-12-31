// =============================================================================
// src/piece/Piece.cpp — Construction 3D a l'echelle 1:1 de l'infirmerie VR-27
// =============================================================================

#include "piece/Piece.h"

#include "NKFileSystem/NkFile.h"
#include "NKLogger/NkLog.h"
#include "NKMath/NkFunctions.h"
#include <cstdio>

using namespace nkentseu;
using namespace nkentseu::renderer;

namespace sygnis {

    namespace {

        NkString NettoyerLigne(const NkString &brute) {
            NkString s = brute;
            while (!s.Empty() && (s[s.Size() - 1] == '\r' || s[s.Size() - 1] == '\n' ||
                                  s[s.Size() - 1] == ' '  || s[s.Size() - 1] == '\t')) {
                s.PopBack();
            }
            usize debut = 0;
            while (debut < s.Size() && (s[debut] == ' ' || s[debut] == '\t')) {
                ++debut;
            }
            return debut > 0 ? s.SubStr(debut) : s;
        }

        void DecouperPointVirgule(const NkString &ligne, NkVector<NkString> &champs) {
            champs.Clear();
            usize debut = 0;
            for (usize i = 0; i <= ligne.Size(); ++i) {
                if (i == ligne.Size() || ligne[i] == ';') {
                    champs.PushBack(ligne.SubStr(debut, i - debut));
                    debut = i + 1;
                }
            }
        }

        bool OuvrirLectureFlexible(NkFile &fichier, const char *cheminRelatif) {
            if (fichier.Open(cheminRelatif, NkFileMode::NK_READ)) {
                return true;
            }
            NkString alt1 = NkString("../../../") + cheminRelatif;
            if (fichier.Open(alt1.CStr(), NkFileMode::NK_READ)) {
                return true;
            }
            NkString alt2 = NkString("../../") + cheminRelatif;
            return fichier.Open(alt2.CStr(), NkFileMode::NK_READ);
        }

        NkMeshHandle ChoisirMaillage(NkMeshSystem *meshes, FormeObjet forme) {
            if (forme == FormeObjet::CYLINDRE) {
                return meshes->GetCylinder(20);
            }
            if (forme == FormeObjet::SPHERE) {
                return meshes->GetSphere(16, 16);
            }
            return meshes->GetCube();
        }

    } // namespace

    bool TroncVueXR::ContientBoite(const NkAABB &b) const noexcept {
        int32 horsProche = 0, horsLoin = 0;
        int32 horsG = 0, horsD = 0, horsH = 0, horsB = 0;

        for (int32 i = 0; i < 8; ++i) {
            const NkVec3f coin = {
                (i & 1) ? b.max.x : b.min.x,
                (i & 2) ? b.max.y : b.min.y,
                (i & 4) ? b.max.z : b.min.z
            };
            const NkVec3f p = invOrient * (coin - posOeil);
            if (p.z > -proche)                ++horsProche;
            if (p.z < -lointain)              ++horsLoin;
            if (p.x + p.z * tanGauche < 0.f)  ++horsG;
            if (p.x + p.z * tanDroite > 0.f)  ++horsD;
            if (p.y + p.z * tanHaut   > 0.f)  ++horsH;
            if (p.y + p.z * tanBas    < 0.f)  ++horsB;
        }
        return !(horsProche == 8 || horsLoin == 8 ||
                 horsG == 8 || horsD == 8 || horsH == 8 || horsB == 8);
    }

    void PieceInfirmerie::CalculerCacheBloc(const NkVec3f &centre,
                                            const NkVec3f &taille,
                                            NkMat4f &outMat,
                                            NkAABB &outAabb) {
        outMat = NkMat4f::Translate(centre) * NkMat4f::Scale(taille);
        const NkVec3f demi = { taille.x * 0.5f, taille.y * 0.5f, taille.z * 0.5f };
        outAabb = {
            { centre.x - demi.x, centre.y - demi.y, centre.z - demi.z },
            { centre.x + demi.x, centre.y + demi.y, centre.z + demi.z }
        };
    }

    void PieceInfirmerie::AjouterBloc(FormeObjet forme,
                                      const NkVec3f &centre,
                                      const NkVec3f &taille,
                                      const NkVec3f &teinte,
                                      float32 rugosite,
                                      float32 metallique) {
        BlocStatique b;
        b.forme = forme;
        b.centre = centre;
        b.taille = taille;
        b.teinte = teinte;
        b.rugosite = rugosite;
        b.metallique = metallique;
        CalculerCacheBloc(centre, taille, b.transformCache, b.aabbCache);
        mArchitecture.PushBack(b);
    }

    bool PieceInfirmerie::Initialiser(const char *cheminObjets) {
        mArchitecture.Clear();
        mObjets.Clear();
        ConstruireArchitecture();

        if (!ChargerObjetsFichier(cheminObjets)) {
            logger.Warnf("[Piece] fichier %s introuvable, chargement de la dotation par defaut\n", cheminObjets);
            ChargerObjetsSecoursParDefaut();
        }

        PreparerCachesImage();
        logger.Infof("[Piece] architecture: %llu blocs | objets charges: %llu\n",
                     (unsigned long long)mArchitecture.Size(),
                     (unsigned long long)mObjets.Size());
        return true;
    }

    void PieceInfirmerie::ConstruireArchitecture() {
        const float32 hx = kDemiLargeurX;    // 1.60 m
        const float32 hy = kHauteurY;        // 2.75 m
        const float32 hz = kDemiProfondeurZ; // 1.90 m
        const float32 ep = 0.08f;            // epaisseur des murs

        // 1. Sol peint rouge brique decoupe en dalles 0.40 x 0.38 m (8 x 10 = 80 dalles)
        // Permet de verifier l'echelle au sol et offre un decoupage spatial propre au culling.
        const int32 nx = 8;
        const int32 nz = 10;
        const float32 dx = (2.f * hx) / (float32)nx;
        const float32 dz = (2.f * hz) / (float32)nz;
        for (int32 ix = 0; ix < nx; ++ix) {
            for (int32 iz = 0; iz < nz; ++iz) {
                const float32 cx = -hx + ((float32)ix + 0.5f) * dx;
                const float32 cz = -hz + ((float32)iz + 0.5f) * dz;
                const bool pair = ((ix + iz) % 2) == 0;
                const NkVec3f colSol = pair
                    ? NkVec3f{ 0.46f, 0.18f, 0.14f }
                    : NkVec3f{ 0.42f, 0.16f, 0.13f };
                AjouterBloc(FormeObjet::BOITE, { cx, -0.02f, cz }, { dx - 0.004f, 0.04f, dz - 0.004f }, colSol, 0.65f);
            }
        }

        // 2. Plafond blanc decoupe en 4x4 panneaux + ampoule centrale (cf. photo 3.jpeg)
        for (int32 ix = 0; ix < 4; ++ix) {
            for (int32 iz = 0; iz < 4; ++iz) {
                const float32 px = -hx + ((float32)ix + 0.5f) * (0.5f * hx);
                const float32 pz = -hz + ((float32)iz + 0.5f) * (0.5f * hz);
                AjouterBloc(FormeObjet::BOITE, { px, hy + 0.02f, pz }, { 0.80f, 0.04f, 0.95f }, { 0.88f, 0.89f, 0.90f }, 0.9f);
            }
        }
        AjouterBloc(FormeObjet::CYLINDRE, { 0.f, hy - 0.04f, 0.f }, { 0.08f, 0.08f, 0.08f }, { 0.30f, 0.30f, 0.32f }, 0.5f);
        AjouterBloc(FormeObjet::SPHERE,   { 0.f, hy - 0.11f, 0.f }, { 0.11f, 0.11f, 0.11f }, { 1.00f, 0.97f, 0.86f }, 0.2f);

        // Couleur creme des murs maçonnes (photos 1..5.jpeg)
        const NkVec3f cremeMur = { 0.83f, 0.80f, 0.69f };
        const NkVec3f plinthe  = { 0.38f, 0.35f, 0.30f };

        // 3. Mur Est (X = +1.60 m) en panneaux + prise murale noire (photo 2.jpeg)
        for (int32 s = 0; s < 4; ++s) {
            const float32 cz = -hz + ((float32)s + 0.5f) * (0.5f * hz);
            AjouterBloc(FormeObjet::BOITE, { hx + ep * 0.5f, hy * 0.5f, cz }, { ep, hy, 0.95f }, cremeMur, 0.88f);
        }
        AjouterBloc(FormeObjet::BOITE, { hx - 0.01f, 0.04f, 0.f }, { 0.02f, 0.08f, 2.f * hz }, plinthe, 0.8f);
        AjouterBloc(FormeObjet::BOITE, { hx - 0.015f, 0.62f, 0.15f }, { 0.03f, 0.09f, 0.09f }, { 0.12f, 0.12f, 0.13f }, 0.4f);

        // 4. Mur Ouest (X = -1.60 m) en panneaux
        for (int32 s = 0; s < 4; ++s) {
            const float32 cz = -hz + ((float32)s + 0.5f) * (0.5f * hz);
            AjouterBloc(FormeObjet::BOITE, { -hx - ep * 0.5f, hy * 0.5f, cz }, { ep, hy, 0.95f }, cremeMur, 0.88f);
        }

        // 5. Mur Nord (Z = -1.90 m) autour de la fenetre [X: -0.60..+0.60, Y: 0.95..2.05]
        AjouterBloc(FormeObjet::BOITE, { 0.f, 0.475f, -hz - ep * 0.5f }, { 2.f * hx, 0.95f, ep }, cremeMur, 0.88f);
        AjouterBloc(FormeObjet::BOITE, { 0.f, 2.40f,  -hz - ep * 0.5f }, { 2.f * hx, 0.70f, ep }, cremeMur, 0.88f);
        AjouterBloc(FormeObjet::BOITE, { -1.10f, 1.50f, -hz - ep * 0.5f }, { 1.00f, 1.10f, ep }, cremeMur, 0.88f);
        AjouterBloc(FormeObjet::BOITE, {  1.10f, 1.50f, -hz - ep * 0.5f }, { 1.00f, 1.10f, ep }, cremeMur, 0.88f);

        // Encadrement metallique bleu + vitrage + barreaux de la fenetre (photo 1.jpeg)
        const NkVec3f bleuCadre = { 0.25f, 0.38f, 0.52f };
        AjouterBloc(FormeObjet::BOITE, {  0.00f, 0.95f, -hz + 0.01f }, { 1.24f, 0.05f, 0.06f }, bleuCadre, 0.45f, 0.3f);
        AjouterBloc(FormeObjet::BOITE, {  0.00f, 2.05f, -hz + 0.01f }, { 1.24f, 0.05f, 0.06f }, bleuCadre, 0.45f, 0.3f);
        AjouterBloc(FormeObjet::BOITE, { -0.60f, 1.50f, -hz + 0.01f }, { 0.05f, 1.10f, 0.06f }, bleuCadre, 0.45f, 0.3f);
        AjouterBloc(FormeObjet::BOITE, {  0.60f, 1.50f, -hz + 0.01f }, { 0.05f, 1.10f, 0.06f }, bleuCadre, 0.45f, 0.3f);
        AjouterBloc(FormeObjet::BOITE, {  0.00f, 1.50f, -hz + 0.01f }, { 0.04f, 1.10f, 0.05f }, bleuCadre, 0.45f, 0.3f);
        AjouterBloc(FormeObjet::BOITE, {  0.00f, 1.50f, -hz - 0.01f }, { 1.16f, 1.06f, 0.02f }, { 0.56f, 0.64f, 0.72f }, 0.25f);
        for (int32 b = -2; b <= 2; ++b) {
            AjouterBloc(FormeObjet::BOITE, { (float32)b * 0.22f, 1.50f, -hz + 0.02f }, { 0.018f, 1.04f, 0.018f }, bleuCadre, 0.5f, 0.4f);
        }

        // 6. Mur Sud (Z = +1.90 m) avec porte en bois [X: -1.35..-0.55, Y: 0..2.00] (photo 4.jpeg)
        AjouterBloc(FormeObjet::BOITE, { -1.475f, 1.00f, hz + ep * 0.5f }, { 0.25f, 2.00f, ep }, cremeMur, 0.88f);
        AjouterBloc(FormeObjet::BOITE, {  0.525f, 1.00f, hz + ep * 0.5f }, { 2.15f, 2.00f, ep }, cremeMur, 0.88f);
        AjouterBloc(FormeObjet::BOITE, {  0.00f, 2.375f, hz + ep * 0.5f }, { 2.f * hx, 0.75f, ep }, cremeMur, 0.88f);
        // Porte en bois massif + poignee metallique
        AjouterBloc(FormeObjet::BOITE, { -0.95f, 1.00f, hz - 0.01f }, { 0.80f, 2.00f, 0.05f }, { 0.42f, 0.25f, 0.14f }, 0.62f);
        AjouterBloc(FormeObjet::SPHERE, { -0.63f, 0.98f, hz - 0.05f }, { 0.05f, 0.05f, 0.05f }, { 0.78f, 0.74f, 0.62f }, 0.3f, 0.8f);

        // 7. Panneau mural d'infirmerie (support 3D + croix verte de premiers secours)
        const NkVec3f posPan = PositionPanneauSpatial();
        AjouterBloc(FormeObjet::BOITE, posPan, { 0.74f, 0.48f, 0.03f }, { 0.12f, 0.16f, 0.22f }, 0.4f);
        AjouterBloc(FormeObjet::BOITE, { posPan.x, posPan.y, posPan.z + 0.018f }, { 0.70f, 0.44f, 0.01f }, { 0.94f, 0.96f, 0.95f }, 0.5f);
        AjouterBloc(FormeObjet::BOITE, { posPan.x - 0.27f, posPan.y + 0.13f, posPan.z + 0.026f }, { 0.10f, 0.03f, 0.01f }, { 0.14f, 0.64f, 0.32f }, 0.4f);
        AjouterBloc(FormeObjet::BOITE, { posPan.x - 0.27f, posPan.y + 0.13f, posPan.z + 0.026f }, { 0.03f, 0.10f, 0.01f }, { 0.14f, 0.64f, 0.32f }, 0.4f);

        // 8. Details du lit d'examen (tete de lit en bois + oreillers bleus, photo 3.jpeg)
        AjouterBloc(FormeObjet::BOITE, { 0.90f, 0.66f, 1.82f }, { 1.40f, 0.34f, 0.14f }, { 0.40f, 0.25f, 0.14f }, 0.7f);
        AjouterBloc(FormeObjet::BOITE, { 0.58f, 0.54f, 1.56f }, { 0.48f, 0.10f, 0.32f }, { 0.16f, 0.26f, 0.48f }, 0.85f);
        AjouterBloc(FormeObjet::BOITE, { 1.20f, 0.54f, 1.56f }, { 0.48f, 0.10f, 0.32f }, { 0.16f, 0.26f, 0.48f }, 0.85f);

        // 9. Metre etalon virtuel de 1.00 m EXACT au sol (Z = -0.95 m, X de -0.50 a +0.50 m)
        // Gradue tous les 10 cm pour verifier l'echelle 1:1 d'un coup d'oeil.
        AjouterBloc(FormeObjet::BOITE, { 0.00f, 0.012f, -0.95f }, { 1.00f, 0.024f, 0.06f }, { 0.95f, 0.82f, 0.12f }, 0.45f);
        for (int32 g = 0; g <= 10; ++g) {
            const float32 gx = -0.50f + (float32)g * 0.10f;
            const bool majeur = (g == 0 || g == 5 || g == 10);
            AjouterBloc(FormeObjet::BOITE,
                        { gx, 0.026f, -0.95f },
                        { majeur ? 0.014f : 0.008f, 0.010f, majeur ? 0.062f : 0.040f },
                        { 0.10f, 0.10f, 0.12f }, 0.4f);
        }
    }

    bool PieceInfirmerie::ChargerObjetsFichier(const char *chemin) {
        NkFile f;
        if (!OuvrirLectureFlexible(f, chemin)) {
            return false;
        }
        NkVector<NkString> lignes = f.ReadLines();
        NkVector<NkString> champs;

        for (usize i = 0; i < lignes.Size(); ++i) {
            NkString l = NettoyerLigne(lignes[i]);
            if (l.Empty() || l[0] == '#') {
                continue;
            }
            DecouperPointVirgule(l, champs);
            if (champs.Size() < 14) {
                continue;
            }

            ObjetPiece obj;
            obj.id = champs[0];
            obj.nom = champs[1];
            if (champs[2] == "cylindre") {
                obj.forme = FormeObjet::CYLINDRE;
            } else if (champs[2] == "sphere") {
                obj.forme = FormeObjet::SPHERE;
            } else {
                obj.forme = FormeObjet::BOITE;
            }

            champs[3].ToFloat(obj.posBase.x);
            champs[4].ToFloat(obj.posBase.y);
            champs[5].ToFloat(obj.posBase.z);
            obj.posInitiale = obj.posBase;

            champs[6].ToFloat(obj.taille.x);
            champs[7].ToFloat(obj.taille.y);
            champs[8].ToFloat(obj.taille.z);

            champs[9].ToFloat(obj.teinte.x);
            champs[10].ToFloat(obj.teinte.y);
            champs[11].ToFloat(obj.teinte.z);

            int32 sais = 0, sec = 0;
            champs[12].ToInt(sais);
            champs[13].ToInt(sec);
            obj.saisissable = (sais != 0);
            obj.estSecours = (sec != 0);
            obj.sale = true;

            mObjets.PushBack(obj);
        }
        return mObjets.Size() >= 5;
    }

    void PieceInfirmerie::ChargerObjetsSecoursParDefaut() {
        auto ajouter = [this](const char *id, const char *nom, FormeObjet f,
                              NkVec3f pos, NkVec3f t, NkVec3f col, bool sais, bool sec) {
            ObjetPiece o;
            o.id = id;
            o.nom = nom;
            o.forme = f;
            o.posBase = pos;
            o.posInitiale = pos;
            o.taille = t;
            o.teinte = col;
            o.saisissable = sais;
            o.estSecours = sec;
            o.sale = true;
            mObjets.PushBack(o);
        };

        ajouter("lit_examen", "Lit d'examen", FormeObjet::BOITE, { 0.90f, 0.0f, 0.95f }, { 1.40f, 0.50f, 1.90f }, { 0.82f, 0.84f, 0.88f }, false, false);
        ajouter("placard_bois", "Placard mural", FormeObjet::BOITE, { -1.325f, 0.0f, 0.25f }, { 0.55f, 2.65f, 1.50f }, { 0.46f, 0.31f, 0.19f }, false, false);
        ajouter("bureau_angle", "Bureau d'angle", FormeObjet::BOITE, { 1.225f, 0.0f, -1.65f }, { 0.75f, 0.75f, 0.50f }, { 0.52f, 0.36f, 0.22f }, false, false);
        ajouter("petite_table", "Table de soins", FormeObjet::BOITE, { 0.40f, 0.0f, -1.475f }, { 0.60f, 0.65f, 0.45f }, { 0.90f, 0.90f, 0.92f }, false, false);
        ajouter("trousse_secours", "Trousse de premiers secours", FormeObjet::BOITE, { 0.40f, 0.65f, -1.475f }, { 0.32f, 0.14f, 0.22f }, { 0.88f, 0.16f, 0.16f }, true, true);
        ajouter("couverture_survie", "Couverture de survie", FormeObjet::BOITE, { 0.90f, 0.50f, 0.45f }, { 0.38f, 0.08f, 0.28f }, { 0.92f, 0.74f, 0.14f }, true, true);
        ajouter("brancard_pliable", "Brancard pliable", FormeObjet::BOITE, { -0.92f, 0.0f, 1.22f }, { 0.18f, 1.85f, 0.52f }, { 0.92f, 0.44f, 0.12f }, true, true);
        ajouter("defibrillateur_dae", "Defibrillateur DAE", FormeObjet::BOITE, { 1.225f, 0.75f, -1.65f }, { 0.26f, 0.24f, 0.16f }, { 0.18f, 0.68f, 0.32f }, true, true);
        ajouter("extincteur_eau", "Extincteur", FormeObjet::CYLINDRE, { -0.42f, 0.0f, 1.72f }, { 0.18f, 0.54f, 0.18f }, { 0.82f, 0.12f, 0.12f }, true, true);
    }

    uint32 PieceInfirmerie::PreparerCachesImage() {
        uint32 recalc = 0;
        for (usize i = 0; i < mObjets.Size(); ++i) {
            ObjetPiece &o = mObjets[i];
            if (o.sale) {
                const NkVec3f centre = { o.posBase.x, o.posBase.y + o.taille.y * 0.5f, o.posBase.z };
                CalculerCacheBloc(centre, o.taille, o.transformCache, o.aabbCache);
                o.sale = false;
                ++recalc;
            }
        }
        return recalc;
    }

    void PieceInfirmerie::SoumettreOeil(NkRender3D *r3d,
                                       NkMeshSystem *meshes,
                                       const TroncVueXR &tronc,
                                       bool modeOptimise,
                                       int32 indexSurvole,
                                       int32 indexSaisi,
                                       uint32 masqueManques,
                                       float32 tempsSec,
                                       StatsRenduPiece &stats) const {
        if (r3d == nullptr || meshes == nullptr) {
            return;
        }

        // 1. Architecture statique
        for (usize i = 0; i < mArchitecture.Size(); ++i) {
            const BlocStatique &b = mArchitecture[i];
            NkDrawCall3D dc;
            dc.mesh = ChoisirMaillage(meshes, b.forme);
            dc.castShadow = false;
            dc.tint = b.teinte;
            dc.roughness = b.rugosite;
            dc.metallic = b.metallique;

            if (modeOptimise) {
                if (!tronc.ContientBoite(b.aabbCache)) {
                    ++stats.elimines;
                    continue;
                }
                dc.transform = b.transformCache;
                dc.aabb = b.aabbCache;
            } else {
                CalculerCacheBloc(b.centre, b.taille, dc.transform, dc.aabb);
                ++stats.cachesRecalcules;
            }

            r3d->Submit(dc);
            ++stats.soumis;
        }

        // 2. Mobilier et equipements de premiers secours
        const float32 onde = 0.5f + 0.5f * math::NkSin(tempsSec * 5.0f);
        for (usize i = 0; i < mObjets.Size(); ++i) {
            const ObjetPiece &o = mObjets[i];
            const bool estManque = (i < 31) && ((masqueManques & (1u << (uint32)i)) != 0u);

            NkMat4f mat;
            NkAABB boite;
            if (modeOptimise) {
                boite = o.aabbCache;
                if (!tronc.ContientBoite(boite)) {
                    ++stats.elimines;
                    continue;
                }
                mat = o.transformCache;
            } else {
                const NkVec3f centre = { o.posBase.x, o.posBase.y + o.taille.y * 0.5f, o.posBase.z };
                CalculerCacheBloc(centre, o.taille, mat, boite);
                ++stats.cachesRecalcules;
            }

            NkVec3f couleur = o.teinte;
            if ((int32)i == indexSaisi) {
                couleur = { 0.25f, 0.92f, 0.55f };
            } else if ((int32)i == indexSurvole) {
                couleur = {
                    math::NkMin(1.f, couleur.x + 0.28f),
                    math::NkMin(1.f, couleur.y + 0.28f),
                    math::NkMin(1.f, couleur.z + 0.28f)
                };
            } else if (estManque) {
                // Mise en valeur apres la partie des objets manques pour la 2e visite (VR-27)
                couleur = {
                    0.55f + 0.45f * onde,
                    0.35f + 0.45f * onde,
                    0.08f
                };
            }

            NkDrawCall3D dc;
            dc.mesh = ChoisirMaillage(meshes, o.forme);
            dc.transform = mat;
            dc.aabb = boite;
            dc.castShadow = false;
            dc.tint = couleur;
            dc.roughness = o.estSecours ? 0.42f : 0.72f;
            dc.metallic = 0.05f;
            r3d->Submit(dc);
            ++stats.soumis;

            // Repere lumineux vertical au-dessus de chaque objet manque
            if (estManque) {
                const NkVec3f balisePos = {
                    o.posBase.x,
                    o.posBase.y + o.taille.y + 0.16f + 0.04f * onde,
                    o.posBase.z
                };
                NkDrawCall3D balise;
                balise.mesh = meshes->GetSphere(12, 12);
                CalculerCacheBloc(balisePos, { 0.09f, 0.09f, 0.09f }, balise.transform, balise.aabb);
                balise.castShadow = false;
                balise.tint = { 1.0f, 0.78f, 0.12f };
                balise.roughness = 0.2f;
                r3d->Submit(balise);
                ++stats.soumis;
            }
        }
    }

    int32 PieceInfirmerie::ChercherObjetParId(const NkString &id) const {
        for (usize i = 0; i < mObjets.Size(); ++i) {
            if (mObjets[i].id == id) {
                return (int32)i;
            }
        }
        return -1;
    }

    void PieceInfirmerie::DeplacerObjet(int32 index, const NkVec3f &nouvellePosBase) {
        if (index < 0 || (usize)index >= mObjets.Size()) {
            return;
        }
        ObjetPiece &o = mObjets[(usize)index];
        const float32 margeX = kDemiLargeurX - o.taille.x * 0.5f - 0.03f;
        const float32 margeZ = kDemiProfondeurZ - o.taille.z * 0.5f - 0.03f;
        o.posBase.x = math::NkClamp(nouvellePosBase.x, -margeX, margeX);
        o.posBase.y = math::NkClamp(nouvellePosBase.y, 0.0f, 1.80f);
        o.posBase.z = math::NkClamp(nouvellePosBase.z, -margeZ, margeZ);
        o.sale = true;
    }

    void PieceInfirmerie::ReinitialiserPositions() {
        for (usize i = 0; i < mObjets.Size(); ++i) {
            mObjets[i].posBase = mObjets[i].posInitiale;
            mObjets[i].sale = true;
        }
    }

    bool PieceInfirmerie::SauvegarderAgencement(const char *cheminFichier) const {
        if (cheminFichier == nullptr || cheminFichier[0] == '\0') {
            return false;
        }
        // Ecriture atomique : fichier temporaire puis remplacement pour eviter tout fichier tronque
        const NkString cheminTmp = NkString(cheminFichier) + ".tmp";
        {
            NkFile f;
            if (!f.Open(cheminTmp.CStr(), NkFileMode::NK_WRITE | NkFileMode::NK_TRUNCATE)) {
                logger.Warnf("[Piece] impossible d'ouvrir %s en ecriture\n", cheminTmp.CStr());
                return false;
            }
            char tampon[256];
            std::snprintf(tampon, sizeof(tampon), "agencement_vr27;1;%llu",
                          (unsigned long long)mObjets.Size());
            f.WriteLine(tampon);
            f.WriteLine("# Format : id;x;y;z (metres, repere infirmerie 1:1)");
            for (usize i = 0; i < mObjets.Size(); ++i) {
                const ObjetPiece &o = mObjets[i];
                std::snprintf(tampon, sizeof(tampon), "%s;%.4f;%.4f;%.4f",
                              o.id.CStr(), o.posBase.x, o.posBase.y, o.posBase.z);
                f.WriteLine(tampon);
            }
            f.Flush();
        }

        // Remplacement du fichier final (remove puis rename pour compatibilite Windows/POSIX)
        (void)std::remove(cheminFichier);
        if (std::rename(cheminTmp.CStr(), cheminFichier) != 0) {
            logger.Warnf("[Piece] echec du renommage %s -> %s\n", cheminTmp.CStr(), cheminFichier);
            return false;
        }

        logger.Infof("[Piece] agencement sauvegarde atomiquement dans %s (%llu objets)\n",
                     cheminFichier, (unsigned long long)mObjets.Size());
        return true;
    }

    bool PieceInfirmerie::RechargerAgencement(const char *cheminFichier) {
        NkFile f;
        if (!OuvrirLectureFlexible(f, cheminFichier)) {
            return false;
        }
        NkVector<NkString> lignes = f.ReadLines();
        if (lignes.Empty()) {
            logger.Warnf("[Piece] sauvegarde %s vide, agencement precedent conserve\n", cheminFichier);
            return false;
        }

        NkVector<NkString> champs;
        usize ligneDepart = 0;
        const NkString entete = NettoyerLigne(lignes[0]);
        if (entete.Find("agencement_vr27;") == 0) {
            DecouperPointVirgule(entete, champs);
            if (champs.Size() < 3 || champs[1] != "1") {
                logger.Warnf("[Piece] entete/version invalide dans %s, agencement precedent conserve\n",
                             cheminFichier);
                return false;
            }
            ligneDepart = 1;
        } else if (!entete.Empty() && entete[0] != '#') {
            logger.Warnf("[Piece] format non reconnu dans %s, agencement precedent conserve\n",
                         cheminFichier);
            return false;
        }

        NkVector<uint8> dejaCharge;
        dejaCharge.Resize(mObjets.Size(), 0);
        uint32 maj = 0;
        uint32 ignores = 0;
        uint32 bornes = 0;

        for (usize i = ligneDepart; i < lignes.Size(); ++i) {
            const NkString l = NettoyerLigne(lignes[i]);
            if (l.Empty() || l[0] == '#') {
                continue;
            }
            DecouperPointVirgule(l, champs);
            if (champs.Size() != 4) {
                ++ignores;
                continue;
            }
            const int32 idx = ChercherObjetParId(champs[0]);
            if (idx < 0 || dejaCharge[(usize)idx] != 0) {
                ++ignores;
                continue;
            }
            NkVec3f p{};
            if (!champs[1].ToFloat(p.x) || !champs[2].ToFloat(p.y) || !champs[3].ToFloat(p.z)) {
                ++ignores;
                continue;
            }
            if (!(p.x > -1e4f && p.x < 1e4f && p.y > -1e4f && p.y < 1e4f && p.z > -1e4f && p.z < 1e4f)) {
                ++ignores;
                continue;
            }
            const ObjetPiece &avant = mObjets[(usize)idx];
            const float32 margeX = kDemiLargeurX - avant.taille.x * 0.5f - 0.03f;
            const float32 margeZ = kDemiProfondeurZ - avant.taille.z * 0.5f - 0.03f;
            if (p.x < -margeX || p.x > margeX || p.y < 0.0f || p.y > 1.80f ||
                p.z < -margeZ || p.z > margeZ) {
                ++bornes;
            }
            DeplacerObjet(idx, p);
            dejaCharge[(usize)idx] = 1;
            ++maj;
        }
        if (maj > 0) {
            PreparerCachesImage();
        }
        logger.Infof("[Piece] agencement recharge depuis %s (%u mis a jour, %u ignores, %u bornes)\n",
                     cheminFichier, maj, ignores, bornes);
        return maj > 0;
    }

    bool PieceInfirmerie::TesterPersistance(const char *cheminValide, const char *cheminCorrompu) {
        const char *cibles[3] = { "trousse_secours", "defibrillateur_dae", "extincteur_eau" };
        const NkVec3f deplacements[3] = {
            { -0.25f, 0.72f, -0.80f },
            {  0.65f, 0.85f, -1.10f },
            {  0.10f, 0.00f,  0.40f }
        };

        NkVec3f attendues[3]{};
        for (int32 i = 0; i < 3; ++i) {
            const int32 idx = ChercherObjetParId(cibles[i]);
            if (idx < 0) {
                logger.Errorf("[TEST_PERSISTANCE] ECHEC objet manquant : %s\n", cibles[i]);
                return false;
            }
            DeplacerObjet(idx, deplacements[i]);
            attendues[i] = mObjets[(usize)idx].posBase;
        }

        if (!SauvegarderAgencement(cheminValide)) {
            logger.Errorf("[TEST_PERSISTANCE] ECHEC sauvegarde\n");
            return false;
        }

        ReinitialiserPositions();
        PreparerCachesImage();

        if (!RechargerAgencement(cheminValide)) {
            logger.Errorf("[TEST_PERSISTANCE] ECHEC rechargement valide\n");
            return false;
        }

        float32 ecartMaxMm = 0.0f;
        for (int32 i = 0; i < 3; ++i) {
            const int32 idx = ChercherObjetParId(cibles[i]);
            const NkVec3f lue = mObjets[(usize)idx].posBase;
            const float32 ex = math::NkFabs(lue.x - attendues[i].x) * 1000.0f;
            const float32 ey = math::NkFabs(lue.y - attendues[i].y) * 1000.0f;
            const float32 ez = math::NkFabs(lue.z - attendues[i].z) * 1000.0f;
            const float32 em = math::NkMax(ex, math::NkMax(ey, ez));
            if (em > ecartMaxMm) ecartMaxMm = em;
        }

        // Test d'un fichier corrompu : mauvaise version, l'agencement en memoire doit rester intact
        {
            NkFile fc;
            if (fc.Open(cheminCorrompu, NkFileMode::NK_WRITE | NkFileMode::NK_TRUNCATE)) {
                fc.WriteLine("agencement_vr27;99;1");
                fc.WriteLine("trousse_secours;999;999;999");
                fc.Flush();
            }
        }
        const bool corrompuRefuse = !RechargerAgencement(cheminCorrompu);
        const int32 idxTrousse = ChercherObjetParId("trousse_secours");
        const float32 deriveApresRefusMm =
            math::NkFabs(mObjets[(usize)idxTrousse].posBase.x - attendues[0].x) * 1000.0f;

        const bool ok = (ecartMaxMm <= 0.5f) && corrompuRefuse && (deriveApresRefusMm <= 0.5f);
        logger.Infof("[TEST_PERSISTANCE] %s | ecartMax=%.3f mm | corrompuRefuse=%s | deriveApresRefus=%.3f mm\n",
                     ok ? "OK" : "ECHEC", ecartMaxMm, corrompuRefuse ? "OUI" : "NON", deriveApresRefusMm);
        return ok;
    }

} // namespace sygnis
