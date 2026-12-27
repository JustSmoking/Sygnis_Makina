// =============================================================================
// src/interaction/Interaction.cpp — Locomotion, rayon, saisie et quiz VR-27
// =============================================================================

#include "interaction/Interaction.h"

#include "NKFileSystem/NkFile.h"
#include "NKLogger/NkLog.h"
#include "NKMath/NkFunctions.h"
#include <cstdio>
#include <cstring>

using namespace nkentseu;
using namespace nkentseu::renderer;
namespace nkxr = nkentseu::xr;

namespace sygnis {

    namespace {

        NkVec3f TournerY(const NkVec3f &v, float32 angleRad) {
            const float32 c = math::NkCos(angleRad);
            const float32 s = math::NkSin(angleRad);
            return { v.x * c + v.z * s, v.y, -v.x * s + v.z * c };
        }

        NkVec3f NormaliserSaufZero(const NkVec3f &v, const NkVec3f &repli) {
            const float32 l2 = v.x * v.x + v.y * v.y + v.z * v.z;
            if (l2 < 1e-8f) {
                return repli;
            }
            const float32 inv = 1.0f / math::NkSqrt(l2);
            return { v.x * inv, v.y * inv, v.z * inv };
        }

        bool IntersecterRayonAABB(const NkVec3f &orig,
                                  const NkVec3f &dir,
                                  const NkAABB &boite,
                                  float32 marge,
                                  float32 &outT) {
            float32 tMin = 0.04f;
            float32 tMax = 6.0f;

            const float32 bMin[3] = { boite.min.x - marge, boite.min.y - marge, boite.min.z - marge };
            const float32 bMax[3] = { boite.max.x + marge, boite.max.y + marge, boite.max.z + marge };
            const float32 o[3]    = { orig.x, orig.y, orig.z };
            const float32 d[3]    = { dir.x, dir.y, dir.z };

            for (int32 a = 0; a < 3; ++a) {
                if (math::NkFabs(d[a]) < 1e-6f) {
                    if (o[a] < bMin[a] || o[a] > bMax[a]) {
                        return false;
                    }
                } else {
                    const float32 invD = 1.0f / d[a];
                    float32 t1 = (bMin[a] - o[a]) * invD;
                    float32 t2 = (bMax[a] - o[a]) * invD;
                    if (t1 > t2) {
                        const float32 tmp = t1;
                        t1 = t2;
                        t2 = tmp;
                    }
                    if (t1 > tMin) tMin = t1;
                    if (t2 < tMax) tMax = t2;
                    if (tMin > tMax) {
                        return false;
                    }
                }
            }
            outT = tMin;
            return true;
        }

        void CopierTexteBorne(char *dst, usize cap, const char *src) {
            if (cap == 0) return;
            std::snprintf(dst, cap, "%s", src ? src : "");
        }

    } // namespace

    bool SystemeInteraction::Initialiser(nkxr::NkXrSession *session,
                                         PieceInfirmerie &piece,
                                         RoleJoueur role,
                                         const char *cheminQuestions) {
        mRole = role;
        // Placement initial distinct : le guide pres du bureau, le visiteur pres de l'entree
        if (role == RoleJoueur::GUIDE) {
            mDecalageMonde = { 0.55f, 0.0f, -0.55f };
        } else {
            mDecalageMonde = { -0.45f, 0.0f, 0.85f };
        }

        if (session != nullptr) {
            mActSelect = mActionSet.CreateAction({ "choisir_objet", nkxr::NkXrActionType::NK_XR_ACTION_BOOL, nkxr::NkXrActionUsage::NK_XR_USAGE_SELECT });
            mActGrab   = mActionSet.CreateAction({ "saisir_objet",  nkxr::NkXrActionType::NK_XR_ACTION_BOOL, nkxr::NkXrActionUsage::NK_XR_USAGE_GRAB });
            mActMove   = mActionSet.CreateAction({ "deplacer",      nkxr::NkXrActionType::NK_XR_ACTION_VEC2, nkxr::NkXrActionUsage::NK_XR_USAGE_MOVE });
            mActAim    = mActionSet.CreateAction({ "visee_droite",  nkxr::NkXrActionType::NK_XR_ACTION_POSE, nkxr::NkXrActionUsage::NK_XR_USAGE_AIM_POSE });
            mActMenu   = mActionSet.CreateAction({ "lancer_quiz",   nkxr::NkXrActionType::NK_XR_ACTION_BOOL, nkxr::NkXrActionUsage::NK_XR_USAGE_MENU });
            session->AttachActionSet(mActionSet);
        }

        ChargerQuestions(piece, cheminQuestions);
        mQuiz.totalQuestions = (uint32)mQuestions.Size();
        return true;
    }

    bool SystemeInteraction::ChargerQuestions(const PieceInfirmerie &piece, const char *chemin) {
        mQuestions.Clear();
        NkFile f;
        bool ouvert = f.Open(chemin, NkFileMode::NK_READ);
        if (!ouvert) {
            NkString alt = NkString("../../../") + chemin;
            ouvert = f.Open(alt.CStr(), NkFileMode::NK_READ);
        }

        if (ouvert) {
            NkVector<NkString> lignes = f.ReadLines();
            for (usize i = 0; i < lignes.Size(); ++i) {
                NkString l = lignes[i];
                while (!l.Empty() && (l[l.Size() - 1] == '\r' || l[l.Size() - 1] == '\n' || l[l.Size() - 1] == ' ')) {
                    l.PopBack();
                }
                if (l.Empty() || l[0] == '#') {
                    continue;
                }
                const usize sep = l.Find(';');
                if (sep == NkString::npos) {
                    continue;
                }
                QuestionSecours q;
                q.idCible = l.SubStr(0, sep);
                q.consigne = l.SubStr(sep + 1);
                q.indexObjet = piece.ChercherObjetParId(q.idCible);
                if (q.indexObjet >= 0) {
                    mQuestions.PushBack(q);
                }
            }
        }

        if (mQuestions.Empty()) {
            // Repli : construit une question par objet de premiers secours charge
            const auto &objs = piece.Objets();
            for (usize i = 0; i < objs.Size(); ++i) {
                if (objs[i].estSecours) {
                    QuestionSecours q;
                    q.idCible = objs[i].id;
                    q.consigne = NkString("Montrez : ") + objs[i].nom;
                    q.indexObjet = (int32)i;
                    mQuestions.PushBack(q);
                }
            }
        }

        mOrdreTirage.Clear();
        for (usize i = 0; i < mQuestions.Size(); ++i) {
            mOrdreTirage.PushBack((uint32)i);
        }
        logger.Infof("[Interaction] %llu questions VR-27 pretes\n", (unsigned long long)mQuestions.Size());
        return !mQuestions.Empty();
    }

    void SystemeInteraction::MelangerQuestions(uint64 graine) {
        if (mOrdreTirage.Size() <= 1) {
            return;
        }
        uint64 etat = graine ^ 0x9E3779B97F4A7C15ULL;
        if (etat == 0) {
            etat = 0xCAFEBABE12345678ULL;
        }
        for (usize i = mOrdreTirage.Size() - 1; i > 0; --i) {
            etat ^= etat << 13;
            etat ^= etat >> 7;
            etat ^= etat << 17;
            const usize j = (usize)(etat % (uint64)(i + 1));
            const uint32 tmp = mOrdreTirage[i];
            mOrdreTirage[i] = mOrdreTirage[j];
            mOrdreTirage[j] = tmp;
        }
    }

    void SystemeInteraction::DemarrerNouvellePartie(const PieceInfirmerie &piece, uint64 graine) {
        (void)piece;
        if (mQuestions.Empty()) {
            return;
        }
        MelangerQuestions(graine);
        mQuiz.phase = PhaseQuiz::EN_COURS;
        mQuiz.numeroQuestion = 1;
        mQuiz.totalQuestions = (uint32)mQuestions.Size();
        mQuiz.score = 0;
        mQuiz.dernierVerdict = 0;
        mQuiz.dernierTempsMs = 0;
        mQuiz.masqueManques = 0;
        PreparerQuestionCourante();
        logger.Infof("[VR-27] nouvelle partie lancee (%u questions melangees)\n", mQuiz.totalQuestions);
    }

    void SystemeInteraction::PreparerQuestionCourante() {
        if (mQuiz.numeroQuestion == 0 || mQuiz.numeroQuestion > mOrdreTirage.Size()) {
            mQuiz.phase = PhaseQuiz::BILAN_SECONDE_VISITE;
            mQuiz.indexObjetCible = -1;
            char bilan[112];
            std::snprintf(bilan, sizeof(bilan),
                          "Fin : %u/%u. Les objets manques sont en surbrillance pour une 2e visite.",
                          mQuiz.score, mQuiz.totalQuestions);
            CopierTexteBorne(mQuiz.texteConsigne, sizeof(mQuiz.texteConsigne), bilan);
            return;
        }
        const QuestionSecours &q = mQuestions[mOrdreTirage[mQuiz.numeroQuestion - 1]];
        mQuiz.indexObjetCible = q.indexObjet;
        mQuiz.tempsQuestionCouranteMs = 0;
        CopierTexteBorne(mQuiz.texteConsigne, sizeof(mQuiz.texteConsigne), q.consigne.CStr());
        (void)mChronoQuestion.Reset();
    }

    int32 SystemeInteraction::LancerRayonObjets(const PieceInfirmerie &piece,
                                                const NkVec3f &origine,
                                                const NkVec3f &direction,
                                                float32 toleranceMetres,
                                                float32 &outDistance,
                                                bool seulementSecours) {
        const auto &objs = piece.Objets();
        float32 meilleurTInteractif = 5.5f;
        int32 meilleurIdxInteractif = -1;
        float32 meilleurTFixe = 5.5f;
        int32 meilleurIdxFixe = -1;

        for (usize i = 0; i < objs.Size(); ++i) {
            if (seulementSecours && !objs[i].estSecours) {
                continue;
            }
            float32 t = 0.f;
            if (IntersecterRayonAABB(origine, direction, objs[i].aabbCache, toleranceMetres, t)) {
                if (objs[i].estSecours || objs[i].saisissable) {
                    if (t < meilleurTInteractif) {
                        meilleurTInteractif = t;
                        meilleurIdxInteractif = (int32)i;
                    }
                } else if (t < meilleurTFixe) {
                    meilleurTFixe = t;
                    meilleurIdxFixe = (int32)i;
                }
            }
        }
        if (meilleurIdxInteractif >= 0) {
            outDistance = meilleurTInteractif;
            return meilleurIdxInteractif;
        }
        outDistance = meilleurTFixe;
        return meilleurIdxFixe;
    }

    void SystemeInteraction::MettreAJour(nkxr::NkXrSession *session,
                                         PieceInfirmerie &piece,
                                         const NkVec3f &posTeteLocale,
                                         const NkQuatf &orientTeteLocale,
                                         nkxr::NkXrTime instantAffichage,
                                         float32 dtSec,
                                         float32 lacetCransRad,
                                         bool clicClavierSelect,
                                         bool clicClavierGrab,
                                         bool clicClavierDemarrer) {
        bool frontSelect = clicClavierSelect;
        bool frontGrab   = clicClavierGrab;
        bool frontMenu   = clicClavierDemarrer;
        NkVec2f stick{ 0.f, 0.f };

        if (session != nullptr) {
            session->SyncActions();

            nkxr::NkXrActionStateBool stSel{}, stGrab{}, stMenu{};
            if (session->GetActionStateBool(mActSelect, stSel) && stSel.current && stSel.changed) {
                frontSelect = true;
            }
            if (session->GetActionStateBool(mActGrab, stGrab) && stGrab.current && stGrab.changed) {
                frontGrab = true;
            }
            if (session->GetActionStateBool(mActMenu, stMenu) && stMenu.current && stMenu.changed) {
                frontMenu = true;
            }

            nkxr::NkXrActionStateVec2 stMove{};
            if (session->GetActionStateVec2(mActMove, stMove) && stMove.active) {
                stick = stMove.current;
            }
        }

        // Direction horizontale du regard (aplatie sur le sol Y=0 et renormalisee, sans toucher a la pose tete)
        const NkVec3f regardLocal = orientTeteLocale * NkVec3f{ 0.f, 0.f, -1.f };
        const NkVec3f regardMonde = TournerY(regardLocal, lacetCransRad);
        const NkVec3f avantSol = NormaliserSaufZero({ regardMonde.x, 0.f, regardMonde.z }, { 0.f, 0.f, -1.f });
        const NkVec3f droiteSol = { -avantSol.z, 0.f, avantSol.x };

        // Normalisation diagonale du stick avant d'appliquer la vitesse de marche confortable (1.35 m/s)
        const float32 mag2 = stick.x * stick.x + stick.y * stick.y;
        if (mag2 > 1.0f) {
            const float32 inv = 1.0f / math::NkSqrt(mag2);
            stick.x *= inv;
            stick.y *= inv;
        }
        const float32 dtBorne = math::NkClamp(dtSec, 0.0f, 0.05f);
        const float32 vitesse = 1.35f;
        mDecalageMonde.x += (avantSol.x * stick.y + droiteSol.x * stick.x) * vitesse * dtBorne;
        mDecalageMonde.z += (avantSol.z * stick.y + droiteSol.z * stick.x) * vitesse * dtBorne;

        // Garde l'utilisateur a l'interieur des murs de l'infirmerie (marge 25 cm)
        const NkVec3f posTeteTournee = TournerY(posTeteLocale, lacetCransRad);
        const float32 mondeX = math::NkClamp(posTeteTournee.x + mDecalageMonde.x,
                                             -PieceInfirmerie::kDemiLargeurX + 0.25f,
                                              PieceInfirmerie::kDemiLargeurX - 0.25f);
        const float32 mondeZ = math::NkClamp(posTeteTournee.z + mDecalageMonde.z,
                                             -PieceInfirmerie::kDemiProfondeurZ + 0.25f,
                                              PieceInfirmerie::kDemiProfondeurZ - 0.25f);
        mDecalageMonde.x = mondeX - posTeteTournee.x;
        mDecalageMonde.z = mondeZ - posTeteTournee.z;

        const NkVec3f posTeteMonde = { mondeX, posTeteTournee.y + mDecalageMonde.y, mondeZ };

        // Pose du rayon de visee : AIM_POSE si disponible, sinon main droite decalee sous le regard
        bool aimOk = false;
        if (session != nullptr) {
            nkxr::NkXrPose poseAim{};
            const nkxr::NkXrSpace espaceStage(nkxr::NkXrSpaceType::NK_XR_SPACE_STAGE);
            if (session->LocateActionPose(mActAim, espaceStage, instantAffichage, poseAim)) {
                const NkVec3f aimTourne = TournerY(poseAim.position, lacetCransRad);
                mOrigineRayon = { aimTourne.x + mDecalageMonde.x,
                                  aimTourne.y + mDecalageMonde.y,
                                  aimTourne.z + mDecalageMonde.z };
                const NkVec3f dirLocale = poseAim.orientation * NkVec3f{ 0.f, 0.f, -1.f };
                mDirectionRayon = NormaliserSaufZero(TournerY(dirLocale, lacetCransRad), regardMonde);
                aimOk = true;
            }
        }
        if (!aimOk) {
            mOrigineRayon = {
                posTeteMonde.x + droiteSol.x * 0.16f,
                posTeteMonde.y - 0.20f,
                posTeteMonde.z + droiteSol.z * 0.16f
            };
            mDirectionRayon = NormaliserSaufZero(regardMonde, { 0.f, 0.f, -1.f });
        }

        // Si un objet est tenu en main, il suit le bout du rayon
        if (mObjetSaisi >= 0) {
            const NkVec3f cible = {
                mOrigineRayon.x + mDirectionRayon.x * mDistanceSaisie,
                math::NkMax(0.0f, mOrigineRayon.y + mDirectionRayon.y * mDistanceSaisie - 0.08f),
                mOrigineRayon.z + mDirectionRayon.z * mDistanceSaisie
            };
            piece.DeplacerObjet(mObjetSaisi, cible);
        }

        mObjetSurvole = LancerRayonObjets(piece, mOrigineRayon, mDirectionRayon, 0.015f, mDistanceImpact);

        // Saisie / depose d'un objet saisissable (reamenagement de la piece)
        if (frontGrab) {
            if (mObjetSaisi >= 0) {
                mDernierObjetPose = mObjetSaisi;
                mDernierePosObjetPose = piece.Objets()[(usize)mObjetSaisi].posBase;
                mObjetSaisi = -1;
            } else if (mObjetSurvole >= 0 && piece.Objets()[(usize)mObjetSurvole].saisissable) {
                mObjetSaisi = mObjetSurvole;
                mDistanceSaisie = math::NkClamp(mDistanceImpact, 0.55f, 1.75f);
            }
        }

        // Chronometre de la question en cours (cote Guide)
        if (mRole == RoleJoueur::GUIDE && mQuiz.phase == PhaseQuiz::EN_COURS) {
            mQuiz.tempsQuestionCouranteMs = (uint32)mChronoQuestion.Elapsed().ToMilliseconds();
        }

        // Lancement d'une partie
        if (frontMenu && mRole == RoleJoueur::GUIDE) {
            DemarrerNouvellePartie(piece, (uint64)nkxr::NkXrSession::Now());
        }

        // Action SELECT : pointer un objet pour repondre au quiz VR-27
        if (frontSelect && mQuiz.phase == PhaseQuiz::EN_COURS) {
            if (mRole == RoleJoueur::VISITEUR) {
                // Le visiteur envoie son geste au Guide : c'est la machine du Guide qui juge !
                ++mCompteurClics;
                mClicVisiteur.enAttente = true;
                mClicVisiteur.seqClic = mCompteurClics;
                mClicVisiteur.numeroQuestion = mQuiz.numeroQuestion;
                mClicVisiteur.origineRayon = mOrigineRayon;
                mClicVisiteur.directionRayon = mDirectionRayon;
                mClicVisiteur.objetPointeLocal = mObjetSurvole;
            } else {
                // En mode solo sur le poste du Guide, le Guide peut aussi tester directement le pointage
                ArbitrerGesteVisiteurCoteGuide(piece, mQuiz.numeroQuestion, mOrigineRayon, mDirectionRayon);
            }
        }
    }

    uint8 SystemeInteraction::ArbitrerGesteVisiteurCoteGuide(const PieceInfirmerie &piece,
                                                             uint32 numeroQuestion,
                                                             const NkVec3f &origineRayon,
                                                             const NkVec3f &directionRayon) {
        if (mQuiz.phase != PhaseQuiz::EN_COURS || numeroQuestion != mQuiz.numeroQuestion) {
            return 0;
        }

        float32 dist = 0.f;
        // Tolerance de 3 cm sur les AABB autoritaires du Guide pour compenser un leger ecart de latence
        const int32 touche = LancerRayonObjets(piece, origineRayon, directionRayon, 0.03f, dist, true);
        if (touche < 0) {
            return 0; // Clic dans le vide : on laisse le visiteur viser un equipement de secours
        }

        mQuiz.dernierTempsMs = (uint32)mChronoQuestion.Elapsed().ToMilliseconds();
        const bool juste = (touche == mQuiz.indexObjetCible);

        if (juste) {
            ++mQuiz.score;
            mQuiz.dernierVerdict = 1;
            mEvenementSon = 1;
        } else {
            mQuiz.dernierVerdict = 2;
            mEvenementSon = 2;
            if (mQuiz.indexObjetCible >= 0 && mQuiz.indexObjetCible < 31) {
                mQuiz.masqueManques |= (1u << (uint32)mQuiz.indexObjetCible);
            }
        }

        logger.Infof("[VR-27 Arbitre Guide] Q%u/%u -> objet pointe=%d attendu=%d | %s en %u ms | score=%u\n",
                     mQuiz.numeroQuestion, mQuiz.totalQuestions, touche, mQuiz.indexObjetCible,
                     juste ? "JUSTE" : "MANQUE", mQuiz.dernierTempsMs, mQuiz.score);

        ++mQuiz.numeroQuestion;
        PreparerQuestionCourante();
        return mQuiz.dernierVerdict;
    }

    void SystemeInteraction::ForcerRayonEtSelection(const PieceInfirmerie &piece,
                                                    const NkVec3f &dir,
                                                    bool declencherSelect) {
        mDirectionRayon = NormaliserSaufZero(dir, mDirectionRayon);
        mObjetSurvole = LancerRayonObjets(piece, mOrigineRayon, mDirectionRayon, 0.015f, mDistanceImpact, false);
        if (declencherSelect && mQuiz.phase == PhaseQuiz::EN_COURS) {
            if (mRole == RoleJoueur::VISITEUR) {
                ++mCompteurClics;
                mClicVisiteur.enAttente = true;
                mClicVisiteur.seqClic = mCompteurClics;
                mClicVisiteur.numeroQuestion = mQuiz.numeroQuestion;
                mClicVisiteur.origineRayon = mOrigineRayon;
                mClicVisiteur.directionRayon = mDirectionRayon;
                mClicVisiteur.objetPointeLocal = mObjetSurvole;
            } else {
                ArbitrerGesteVisiteurCoteGuide(piece, mQuiz.numeroQuestion, mOrigineRayon, mDirectionRayon);
            }
        }
    }

    void SystemeInteraction::AppliquerEtatRecuDuGuide(const EtatQuizPartage &etat) {
        if (etat.dernierVerdict != 0 &&
            (etat.numeroQuestion != mQuiz.numeroQuestion || etat.phase != mQuiz.phase)) {
            mEvenementSon = etat.dernierVerdict;
        }
        mQuiz = etat;
    }

    bool SystemeInteraction::ObjetVientDEtrePose(int32 &outIdx, NkVec3f &outPos) {
        if (mDernierObjetPose < 0) {
            return false;
        }
        outIdx = mDernierObjetPose;
        outPos = mDernierePosObjetPose;
        mDernierObjetPose = -1;
        return true;
    }

    bool SystemeInteraction::ConsommerDemandeClicVisiteur(DemandeClicVisiteur &outClic) {
        if (!mClicVisiteur.enAttente) {
            return false;
        }
        outClic = mClicVisiteur;
        mClicVisiteur.enAttente = false;
        return true;
    }

    uint8 SystemeInteraction::ConsommerEvenementSonore() {
        const uint8 ev = mEvenementSon;
        mEvenementSon = 0;
        return ev;
    }

    void SystemeInteraction::SoumettreRayon3D(NkRender3D *r3d, NkMeshSystem *meshes) const {
        if (r3d == nullptr || meshes == nullptr) {
            return;
        }
        // Trace le rayon de visee par petits segments 3D + curseur au point vise
        const int32 nb = 8;
        const float32 L = math::NkClamp(mDistanceImpact, 0.25f, 3.5f);
        const NkVec3f teinteRayon = (mObjetSurvole >= 0)
            ? NkVec3f{ 0.20f, 0.95f, 0.55f }
            : NkVec3f{ 0.30f, 0.78f, 0.98f };

        for (int32 s = 1; s <= nb; ++s) {
            const float32 t = ((float32)s / (float32)nb) * L;
            const NkVec3f pt = {
                mOrigineRayon.x + mDirectionRayon.x * t,
                mOrigineRayon.y + mDirectionRayon.y * t,
                mOrigineRayon.z + mDirectionRayon.z * t
            };
            const float32 r = (s == nb) ? 0.026f : 0.011f;
            NkDrawCall3D dc;
            dc.mesh = meshes->GetSphere(8, 8);
            dc.transform = NkMat4f::Translate(pt) * NkMat4f::Scale({ r, r, r });
            dc.aabb = { { pt.x - r, pt.y - r, pt.z - r }, { pt.x + r, pt.y + r, pt.z + r } };
            dc.castShadow = false;
            dc.tint = teinteRayon;
            dc.roughness = 0.2f;
            r3d->Submit(dc);
        }
    }

} // namespace sygnis
