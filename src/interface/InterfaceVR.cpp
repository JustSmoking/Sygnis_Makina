// =============================================================================
// src/interface/InterfaceVR.cpp — Panneau spatial 3D et son place (NKAudio)
// =============================================================================

#include "interface/InterfaceVR.h"

#include "NKLogger/NkLog.h"
#include "NKMath/NkFunctions.h"
#include <cstdio>

using namespace nkentseu;
using namespace nkentseu::renderer;

namespace sygnis {

    namespace {

        bool ProjeterPointDansOeil(const NkVec3f &monde,
                                   const NkVec3f &posOeil,
                                   const NkQuatf &orientOeil,
                                   const xr::NkXrFov &fov,
                                   const NkRectF &zone,
                                   NkVec2f &outEcran,
                                   float32 &outProfondeur) {
            const NkVec3f local = orientOeil.Conjugate() * (monde - posOeil);
            if (local.z > -0.15f) {
                return false;
            }
            outProfondeur = -local.z;
            const float32 tx = local.x / outProfondeur;
            const float32 ty = local.y / outProfondeur;
            const float32 g = math::NkTan(fov.angleLeft);
            const float32 d = math::NkTan(fov.angleRight);
            const float32 h = math::NkTan(fov.angleUp);
            const float32 b = math::NkTan(fov.angleDown);
            const float32 u = (tx - g) / (d - g);
            const float32 v = (h - ty) / (h - b);
            outEcran = { zone.x + u * zone.w, zone.y + v * zone.h };
            return (u >= -0.15f && u <= 1.15f && v >= -0.15f && v <= 1.15f);
        }

    } // namespace

    bool SystemeInterfaceVR::Initialiser(NkTextRenderer *texte, bool activerAudio) {
        if (texte != nullptr) {
            mPolice = texte->GetDefaultFont();
        }
        // Geometrie du panneau spatial (mur Nord Z=-1.86 m) : hauteur de lettre 45 mm lue a 2.20 m (~1.17 deg)
        logger.Infof("[InterfaceVR] panneau spatial 0.96x0.44 m | lettre=45 mm | distance=2.20 m | angle=1.17 deg\n");

        mAudioActif = false;
        if (activerAudio) {
            audio::AudioEngineConfig acfg;
            acfg.enableHrtf = true;
            acfg.masterVolume = 0.28f;
            audio::AudioEngine &eng = audio::AudioEngine::Instance();
            if (eng.Initialize(acfg)) {
                eng.GenerateSyntheticHrtf();

                const NkVec3f posSon = PieceInfirmerie::PositionSourceAudio();
                audio::VoiceParams vp;
                vp.volume = 0.35f;
                vp.looping = true;
                vp.source3d.position[0] = posSon.x;
                vp.source3d.position[1] = posSon.y;
                vp.source3d.position[2] = posSon.z;
                vp.source3d.minDistance = 0.45f;
                vp.source3d.maxDistance = 5.50f;
                vp.source3d.rolloffFactor = 1.15f;

                // Synthese procedurale sans allocation : bip de veille DAE toutes les 2 s
                // + carillon court lors d'une reponse juste ou manquee.
                NkAtomic<int32> *ptrSignal = &mSignalFeedback;
                mVoixBalise = eng.PlayProcedural(
                    [ptrSignal](float32 *buffer, int32 frames, int32 channels) {
                        static uint64 curseurSamples = 0;
                        static int32 feedbackCourant = 0;
                        static int32 restantFeedback = 0;
                        const float32 sr = 48000.f;
                        const float32 deuxPi = 6.2831853f;

                        const int32 sig = ptrSignal->Exchange(0);
                        if (sig != 0) {
                            feedbackCourant = sig;
                            restantFeedback = (int32)(0.26f * sr);
                        }

                        for (int32 i = 0; i < frames; ++i) {
                            const float32 t = (float32)(curseurSamples % 96000ULL) / sr;
                            float32 echantillon = 0.0f;

                            // Bip doux de veille du DAE (60 ms toutes les 2.0 s, 880 Hz)
                            if (t < 0.060f) {
                                const float32 env = math::NkSin((t / 0.060f) * 3.1415926f);
                                echantillon += 0.16f * env * math::NkSin(deuxPi * 880.f * t);
                            }

                            // Retour sonore ponctuel du quiz VR-27
                            if (restantFeedback > 0) {
                                const float32 avancement = 1.0f - ((float32)restantFeedback / (0.26f * sr));
                                float32 freq = 240.f;
                                if (feedbackCourant == 1) {
                                    freq = (avancement < 0.5f) ? 660.f : 880.f;
                                }
                                const float32 env = (1.0f - avancement);
                                echantillon += 0.30f * env * math::NkSin(deuxPi * freq * avancement * 0.26f);
                                --restantFeedback;
                            }

                            for (int32 c = 0; c < channels; ++c) {
                                buffer[i * channels + c] = echantillon;
                            }
                            ++curseurSamples;
                        }
                    },
                    vp);

                eng.SetSourcePositional(mVoixBalise, true);
                eng.SetSourcePosition(mVoixBalise, posSon.x, posSon.y, posSon.z);
                eng.SetSourceHRTF(mVoixBalise, true);
                mAudioActif = true;
                logger.Infof("[InterfaceVR] audio 3D HRTF actif sur le poste DAE (%.2f, %.2f, %.2f)\n",
                             posSon.x, posSon.y, posSon.z);
            } else {
                logger.Warnf("[InterfaceVR] peripherique audio indisponible, poursuite en mode silencieux\n");
            }
        }
        return true;
    }

    void SystemeInterfaceVR::Arreter() {
        if (mAudioActif) {
            audio::AudioEngine &eng = audio::AudioEngine::Instance();
            if (eng.IsInitialized()) {
                eng.StopAll();
                eng.Shutdown();
            }
            mAudioActif = false;
        }
    }

    void SystemeInterfaceVR::MettreAJourAudio3D(const NkVec3f &posTeteMonde,
                                                const NkVec3f &avantTete,
                                                const NkVec3f &hautTete,
                                                uint8 evenementQuiz) {
        if (!mAudioActif) {
            return;
        }
        if (evenementQuiz != 0) {
            mSignalFeedback.Store((int32)evenementQuiz);
        }
        audio::AudioEngine &eng = audio::AudioEngine::Instance();
        if (eng.IsInitialized()) {
            eng.SetListenerPosition(posTeteMonde.x, posTeteMonde.y, posTeteMonde.z);
            eng.SetListenerOrientation(avantTete.x, avantTete.y, avantTete.z,
                                       hautTete.x, hautTete.y, hautTete.z);
        }
    }

    void SystemeInterfaceVR::DessinerPanneauDansOeil(NkRender2D *r2d,
                                                     NkTextRenderer *txt,
                                                     const NkRectF &zoneOeil,
                                                     const NkVec3f &posOeilMonde,
                                                     const NkQuatf &orientOeilMonde,
                                                     const xr::NkXrFov &fovOeil,
                                                     const EtatQuizPartage &quiz,
                                                     const InfosAffichageHUD &hud) const {
        if (r2d == nullptr || txt == nullptr) {
            return;
        }

        r2d->PushClip(zoneOeil);

        // Projection du panneau mural 3D dans cet oeil (avec vraie parallaxe binoculaire)
        const NkVec3f ancre = PieceInfirmerie::PositionPanneauSpatial();
        NkVec2f centreEcran{};
        float32 prof = 2.0f;
        if (ProjeterPointDansOeil({ ancre.x + 0.03f, ancre.y + 0.08f, ancre.z + 0.035f },
                                  posOeilMonde, orientOeilMonde, fovOeil, zoneOeil, centreEcran, prof)) {
            const float32 echelle = math::NkClamp(2.2f / prof, 0.60f, 1.45f);
            const float32 tTitre = 14.f * echelle;
            const float32 tCorps = 12.f * echelle;

            const NkRectF fondPan = {
                centreEcran.x - 122.f * echelle,
                centreEcran.y - 32.f * echelle,
                290.f * echelle,
                72.f * echelle
            };
            r2d->FillRoundRect(fondPan, { 0.06f, 0.11f, 0.15f, 0.88f }, 6.f);

            char ligneRole[96];
            std::snprintf(ligneRole, sizeof(ligneRole), "INFIRMERIE VR-27 (%s)",
                          hud.role == RoleJoueur::GUIDE ? "POSTE GUIDE" : "DELEGUE VISITEUR");
            txt->DrawText({ centreEcran.x - 114.f * echelle, centreEcran.y - 26.f * echelle },
                          ligneRole, mPolice, tTitre, 0xFF9FF5FF);

            txt->DrawText({ centreEcran.x - 114.f * echelle, centreEcran.y - 4.f * echelle },
                          quiz.texteConsigne, mPolice, tCorps, 0xFFFFFFFF);

            char ligneScore[96];
            if (quiz.phase == PhaseQuiz::EN_COURS) {
                std::snprintf(ligneScore, sizeof(ligneScore),
                              "Question %u/%u | Score %u | Temps %.1f s",
                              quiz.numeroQuestion, quiz.totalQuestions, quiz.score,
                              (float32)quiz.tempsQuestionCouranteMs / 1000.f);
            } else {
                std::snprintf(ligneScore, sizeof(ligneScore),
                              "Score %u/%u | Dernier temps %.2f s",
                              quiz.score, quiz.totalQuestions,
                              (float32)quiz.dernierTempsMs / 1000.f);
            }
            txt->DrawText({ centreEcran.x - 114.f * echelle, centreEcran.y + 18.f * echelle },
                          ligneScore, mPolice, tCorps, 0xFFE6B8FF);
        }

        // Reticule discret + nom de l'objet pointe dans chaque oeil
        if (!hud.nomObjetSurvole.Empty()) {
            const NkRectF boiteNom = {
                zoneOeil.x + zoneOeil.w * 0.5f - 135.f,
                zoneOeil.y + 10.f,
                270.f,
                24.f
            };
            r2d->FillRoundRect(boiteNom, { 0.07f, 0.11f, 0.16f, 0.82f }, 5.f);
            txt->DrawTextCentered(boiteNom, hud.nomObjetSurvole.CStr(), mPolice, 13.f, 0xFFFFFFFF);
        }

        r2d->PopClip();
    }

    void SystemeInterfaceVR::DessinerBandeauSimulateur(NkRender2D *r2d,
                                                       NkTextRenderer *txt,
                                                       uint32 largeurFenetre,
                                                       uint32 hauteurFenetre,
                                                       const EtatQuizPartage &quiz,
                                                       const InfosAffichageHUD &hud) const {
        if (r2d == nullptr || txt == nullptr) {
            return;
        }

        const float32 w = (float32)largeurFenetre;
        const float32 h = (float32)hauteurFenetre;
        r2d->FillRect({ 0.f, h - 46.f, w, 46.f }, { 0.05f, 0.07f, 0.10f, 0.88f });

        char l1[200];
        const char *verdictTxt = (quiz.dernierVerdict == 1) ? "JUSTE"
                               : (quiz.dernierVerdict == 2) ? "MANQUE" : "-";
        std::snprintf(l1, sizeof(l1),
                      "[%s] %s  |  Score: %u/%u (dernier: %s en %.2f s)",
                      hud.role == RoleJoueur::GUIDE ? "GUIDE" : "VISITEUR",
                      quiz.texteConsigne,
                      quiz.score, quiz.totalQuestions, verdictTxt,
                      (float32)quiz.dernierTempsMs / 1000.f);
        txt->DrawText({ 10.f, h - 41.f }, l1, mPolice, 13.f, 0xFFFFFFFF);

        char l2[220];
        std::snprintf(l2, sizeof(l2),
                      "%.1f FPS (%.2f ms) | %s | Culling:%s (soumis:%u elim:%u) | IPD:%.1f mm | Reseau 2e tete:%s (RTT:%.2f ms)",
                      hud.fps, hud.msImage,
                      hud.modeStereo ? "STEREO 2 yeux" : "MONO 1 oeil",
                      hud.modeOptimise ? "ON" : "OFF",
                      hud.blocsSoumis, hud.blocsElimines,
                      hud.ipdMetres * 1000.f,
                      hud.pairConnecte ? "CONNECTE" : "attente",
                      hud.latenceRttMs);
        txt->DrawText({ 10.f, h - 21.f }, l2, mPolice, 12.f, 0xFFE0C8FF);
    }

} // namespace sygnis
