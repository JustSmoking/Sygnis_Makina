#pragma once
// =============================================================================
// src/interaction/Interaction.h — Actions NKXR, locomotion par decalage monde,
// rayon de visee, saisie/pose d'objets et arbitrage du quiz VR-27.
// =============================================================================

#include "piece/Piece.h"
#include "NKXR/NKXR.h"
#include "NKTime/NkChrono.h"

namespace sygnis {

    enum class RoleJoueur : nkentseu::uint8 {
        GUIDE = 0,
        VISITEUR = 1
    };

    enum class PhaseQuiz : nkentseu::uint8 {
        ATTENTE = 0,
        EN_COURS = 1,
        BILAN_SECONDE_VISITE = 2
    };

    struct QuestionSecours {
        nkentseu::NkString idCible;
        nkentseu::NkString consigne;
        nkentseu::int32 indexObjet = -1;
    };

    struct EtatQuizPartage {
        PhaseQuiz phase = PhaseQuiz::ATTENTE;
        nkentseu::uint32 numeroQuestion = 0;
        nkentseu::uint32 totalQuestions = 0;
        nkentseu::int32 indexObjetCible = -1;
        nkentseu::uint32 score = 0;
        nkentseu::uint8 dernierVerdict = 0; // 0 = aucun, 1 = juste, 2 = manque
        nkentseu::uint32 dernierTempsMs = 0;
        nkentseu::uint32 tempsQuestionCouranteMs = 0;
        nkentseu::uint32 masqueManques = 0;
        char texteConsigne[112] = "Appuyez sur Entree (ou Menu) pour lancer la visite guidee.";
    };

    struct DemandeClicVisiteur {
        bool enAttente = false;
        nkentseu::uint32 seqClic = 0;
        nkentseu::uint32 numeroQuestion = 0;
        nkentseu::math::NkVec3f origineRayon{ 0.f, 1.6f, 0.f };
        nkentseu::math::NkVec3f directionRayon{ 0.f, 0.f, -1.f };
        nkentseu::int32 objetPointeLocal = -1;
    };

    class SystemeInteraction {
    public:
        bool Initialiser(nkentseu::xr::NkXrSession *session,
                         PieceInfirmerie &piece,
                         RoleJoueur role,
                         const char *cheminQuestions);

        // Synchronise les actions NKXR, met a jour le decalage monde et le rayon.
        void MettreAJour(nkentseu::xr::NkXrSession *session,
                         PieceInfirmerie &piece,
                         const nkentseu::math::NkVec3f &posTeteLocale,
                         const nkentseu::math::NkQuatf &orientTeteLocale,
                         nkentseu::xr::NkXrTime instantAffichage,
                         nkentseu::float32 dtSec,
                         nkentseu::float32 lacetCransRad,
                         bool clicClavierSelect,
                         bool clicClavierGrab,
                         bool clicClavierDemarrer);

        // Test analytique rayon -> AABB sur tous les objets de la piece.
        static nkentseu::int32 LancerRayonObjets(const PieceInfirmerie &piece,
                                                 const nkentseu::math::NkVec3f &origine,
                                                 const nkentseu::math::NkVec3f &direction,
                                                 nkentseu::float32 toleranceMetres,
                                                 nkentseu::float32 &outDistance,
                                                 bool seulementSecours = false);

        // Demarre une nouvelle partie (cote Guide) en melangeant l'ordre des questions.
        void DemarrerNouvellePartie(const PieceInfirmerie &piece, nkentseu::uint64 graine);

        // Arbitrage AUTORITAIRE sur la machine du Guide d'un geste fait chez le Visiteur.
        // Retourne 1 si juste, 2 si manque, 0 si ignore (hors phase ou doublon).
        nkentseu::uint8 ArbitrerGesteVisiteurCoteGuide(const PieceInfirmerie &piece,
                                                       nkentseu::uint32 numeroQuestion,
                                                       const nkentseu::math::NkVec3f &origineRayon,
                                                       const nkentseu::math::NkVec3f &directionRayon);

        // Applique un etat recu du Guide sur la machine du Visiteur.
        void AppliquerEtatRecuDuGuide(const EtatQuizPartage &etat);

        // Dessine le rayon local et le pointeur 3D dans la scene.
        void SoumettreRayon3D(nkentseu::renderer::NkRender3D *r3d,
                              nkentseu::renderer::NkMeshSystem *meshes) const;

        const nkentseu::math::NkVec3f &DecalageMonde() const { return mDecalageMonde; }
        void DefinirDecalageMonde(const nkentseu::math::NkVec3f &d) { mDecalageMonde = d; }

        const nkentseu::math::NkVec3f &OrigineRayon() const { return mOrigineRayon; }
        const nkentseu::math::NkVec3f &DirectionRayon() const { return mDirectionRayon; }
        void ForcerRayonEtSelection(const PieceInfirmerie &piece,
                                    const nkentseu::math::NkVec3f &dir,
                                    bool declencherSelect);
        nkentseu::float32 LongueurRayon() const { return mDistanceImpact; }

        nkentseu::int32 ObjetSurvole() const { return mObjetSurvole; }
        nkentseu::int32 ObjetSaisi() const { return mObjetSaisi; }
        bool ObjetVientDEtrePose(nkentseu::int32 &outIdx, nkentseu::math::NkVec3f &outPos);

        const EtatQuizPartage &EtatQuiz() const { return mQuiz; }
        bool ConsommerDemandeClicVisiteur(DemandeClicVisiteur &outClic);
        nkentseu::uint8 ConsommerEvenementSonore(); // 0 = rien, 1 = succes, 2 = erreur

    private:
        bool ChargerQuestions(const PieceInfirmerie &piece, const char *chemin);
        void MelangerQuestions(nkentseu::uint64 graine);
        void PreparerQuestionCourante();

        RoleJoueur mRole = RoleJoueur::GUIDE;

        nkentseu::xr::NkXrActionSet mActionSet;
        nkentseu::xr::NkXrActionHandle mActSelect = nkentseu::xr::NK_XR_ACTION_INVALID;
        nkentseu::xr::NkXrActionHandle mActGrab   = nkentseu::xr::NK_XR_ACTION_INVALID;
        nkentseu::xr::NkXrActionHandle mActMove   = nkentseu::xr::NK_XR_ACTION_INVALID;
        nkentseu::xr::NkXrActionHandle mActAim    = nkentseu::xr::NK_XR_ACTION_INVALID;
        nkentseu::xr::NkXrActionHandle mActMenu   = nkentseu::xr::NK_XR_ACTION_INVALID;

        nkentseu::math::NkVec3f mDecalageMonde{ 0.0f, 0.0f, 0.55f };
        nkentseu::math::NkVec3f mOrigineRayon{ 0.0f, 1.5f, 0.55f };
        nkentseu::math::NkVec3f mDirectionRayon{ 0.0f, 0.0f, -1.0f };
        nkentseu::float32 mDistanceImpact = 2.5f;

        nkentseu::int32 mObjetSurvole = -1;
        nkentseu::int32 mObjetSaisi = -1;
        nkentseu::float32 mDistanceSaisie = 1.15f;
        nkentseu::int32 mDernierObjetPose = -1;
        nkentseu::math::NkVec3f mDernierePosObjetPose{ 0.f, 0.f, 0.f };

        nkentseu::NkVector<QuestionSecours> mQuestions;
        nkentseu::NkVector<nkentseu::uint32> mOrdreTirage;
        EtatQuizPartage mQuiz{};
        nkentseu::NkChrono mChronoQuestion;
        DemandeClicVisiteur mClicVisiteur{};
        nkentseu::uint32 mCompteurClics = 0;
        nkentseu::uint8 mEvenementSon = 0;
    };

} // namespace sygnis
