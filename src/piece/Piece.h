#pragma once
// =============================================================================
// src/piece/Piece.h — Geometrie 1:1 de l'infirmerie (3.20 x 2.75 x 3.80 m),
// chargement des objets depuis fichier, sauvegarde/rechargement et caches AABB.
// =============================================================================

#include "NKCore/NkTypes.h"
#include "NKContainers/Sequential/NkVector.h"
#include "NKContainers/String/NkString.h"
#include "NKMath/NKMath.h"
#include "NKRenderer/Core/NkCamera.h"
#include "NKRenderer/Mesh/NkMeshSystem.h"
#include "NKRenderer/Tools/Render3D/NkRender3D.h"

namespace sygnis {

    enum class FormeObjet : nkentseu::uint8 {
        BOITE = 0,
        CYLINDRE = 1,
        SPHERE = 2
    };

    struct BlocStatique {
        FormeObjet forme = FormeObjet::BOITE;
        nkentseu::math::NkVec3f centre{ 0.f, 0.f, 0.f };
        nkentseu::math::NkVec3f taille{ 1.f, 1.f, 1.f };
        nkentseu::math::NkVec3f teinte{ 0.8f, 0.8f, 0.8f };
        nkentseu::float32 rugosite = 0.75f;
        nkentseu::float32 metallique = 0.0f;
        nkentseu::math::NkMat4f transformCache = nkentseu::math::NkMat4f::Identity();
        nkentseu::renderer::NkAABB aabbCache{};
    };

    struct ObjetPiece {
        nkentseu::NkString id;
        nkentseu::NkString nom;
        FormeObjet forme = FormeObjet::BOITE;
        nkentseu::math::NkVec3f posBase{ 0.f, 0.f, 0.f };
        nkentseu::math::NkVec3f posInitiale{ 0.f, 0.f, 0.f };
        nkentseu::math::NkVec3f taille{ 0.2f, 0.2f, 0.2f };
        nkentseu::math::NkVec3f teinte{ 0.8f, 0.8f, 0.8f };
        bool saisissable = false;
        bool estSecours = false;
        bool sale = true;
        nkentseu::math::NkMat4f transformCache = nkentseu::math::NkMat4f::Identity();
        nkentseu::renderer::NkAABB aabbCache{};
    };

    struct TroncVueXR {
        nkentseu::math::NkVec3f posOeil{ 0.f, 0.f, 0.f };
        nkentseu::math::NkQuatf invOrient{};
        nkentseu::float32 tanGauche = -1.f;
        nkentseu::float32 tanDroite =  1.f;
        nkentseu::float32 tanHaut   =  1.f;
        nkentseu::float32 tanBas    = -1.f;
        nkentseu::float32 proche    = 0.05f;
        nkentseu::float32 lointain  = 25.0f;

        bool ContientBoite(const nkentseu::renderer::NkAABB &b) const noexcept;
    };

    struct StatsRenduPiece {
        nkentseu::uint32 soumis = 0;
        nkentseu::uint32 elimines = 0;
        nkentseu::uint32 cachesRecalcules = 0;
    };

    class PieceInfirmerie {
    public:
        static constexpr nkentseu::float32 kDemiLargeurX    = 1.60f; // 3.20 m
        static constexpr nkentseu::float32 kHauteurY        = 2.75f; // 2.75 m
        static constexpr nkentseu::float32 kDemiProfondeurZ = 1.90f; // 3.80 m

        bool Initialiser(const char *cheminObjets);

        // Met a jour une seule fois par image les matrices/AABB des objets marques sales.
        nkentseu::uint32 PreparerCachesImage();

        // Soumet l'architecture, le metre etalon et les objets a NkRender3D pour un oeil.
        void SoumettreOeil(nkentseu::renderer::NkRender3D *r3d,
                           nkentseu::renderer::NkMeshSystem *meshes,
                           const TroncVueXR &tronc,
                           bool modeOptimise,
                           nkentseu::int32 indexSurvole,
                           nkentseu::int32 indexSaisi,
                           nkentseu::uint32 masqueManques,
                           nkentseu::float32 tempsSec,
                           StatsRenduPiece &stats) const;

        bool SauvegarderAgencement(const char *cheminFichier) const;
        bool RechargerAgencement(const char *cheminFichier);
        // Verifie sauvegarde -> reinitialisation -> rechargement + refus d'un fichier corrompu.
        bool TesterPersistance(const char *cheminValide, const char *cheminCorrompu);
        void ReinitialiserPositions();

        nkentseu::int32 ChercherObjetParId(const nkentseu::NkString &id) const;
        void DeplacerObjet(nkentseu::int32 index, const nkentseu::math::NkVec3f &nouvellePosBase);

        const nkentseu::NkVector<ObjetPiece> &Objets() const { return mObjets; }
        nkentseu::NkVector<ObjetPiece> &ObjetsMut() { return mObjets; }
        nkentseu::usize NbBlocsStatiques() const { return mArchitecture.Size(); }

        // Position du panneau mural d'instructions dans la piece
        static nkentseu::math::NkVec3f PositionPanneauSpatial() {
            return { -0.78f, 1.52f, -kDemiProfondeurZ + 0.04f };
        }

        // Position de la source sonore 3D (poste DAE sur le bureau d'angle)
        static nkentseu::math::NkVec3f PositionSourceAudio() {
            return { 1.225f, 0.90f, -1.65f };
        }

    private:
        void ConstruireArchitecture();
        void AjouterBloc(FormeObjet forme,
                         const nkentseu::math::NkVec3f &centre,
                         const nkentseu::math::NkVec3f &taille,
                         const nkentseu::math::NkVec3f &teinte,
                         nkentseu::float32 rugosite = 0.78f,
                         nkentseu::float32 metallique = 0.0f);
        bool ChargerObjetsFichier(const char *chemin);
        void ChargerObjetsSecoursParDefaut();
        static void CalculerCacheBloc(const nkentseu::math::NkVec3f &centre,
                                      const nkentseu::math::NkVec3f &taille,
                                      nkentseu::math::NkMat4f &outMat,
                                      nkentseu::renderer::NkAABB &outAabb);

        nkentseu::NkVector<BlocStatique> mArchitecture;
        nkentseu::NkVector<ObjetPiece> mObjets;
    };

} // namespace sygnis
