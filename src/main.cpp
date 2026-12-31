// =============================================================================
// src/main.cpp — SygnisMakina (VR-27 : L'infirmerie et le materiel de premiers secours)
//
// Kits : R3D 1.1.0 (NKXR, NKRenderer, NKRHI, NKAudio, NKTime) + NKCanvasReseau 1.1.0 (NKNetwork)
//
// Options ligne de commande :
//   --guide                 lance en poste Guide (ecoute UDP 7777 -> pair 7778)
//   --visiteur              lance en poste Delegue Visiteur (ecoute UDP 7778 -> pair 7777)
//   --port <N>              force le port UDP local
//   --pair <hote:port>      adresse IP:port de la seconde machine (ex: 192.168.1.12:7777)
//   --mono                  rend un seul oeil (mesure S4 du cout de la stereo)
//   --sans-optim            coupe le frustum culling et le cache de matrices (mesure S4 avant/apres)
//   --sans-vsync            desactive VSync et le plafond FPS pour mesurer le vrai temps CPU/GPU
//   --sans-prediction       localise les vues a Now() au lieu de predictedDisplayTime
//   --ipd <metres>          ecart interpupillaire initial (defaut 0.063 ; touches +/- en direct)
//   --images <N>            arret automatique apres N images avec bilan [MESURE] au journal
//   --auto-visite           scenario automatise (rotation tete + quiz VR-27) pour banc reproductible
//   --muet                  coupe la sortie audio (utile lors des bancs de rendu purs)
// =============================================================================

#include "NKWindow/NKMain.h"
#include "NKWindow/Core/NkWindow.h"
#include "NKWindow/Core/NkWindowConfig.h"
#include "NKEvent/NkEventSystem.h"
#include "NKEvent/NkWindowEvent.h"
#include "NKEvent/NkKeyboardEvent.h"
#include "NKLogger/NkLog.h"
#include "NKMath/NkFunctions.h"

#include "NKRHI/Core/NkDeviceFactory.h"
#include "NKRenderer/NkRenderer.h"
#include "NKRenderer/Core/NkCamera.h"
#include "NKRenderer/Core/NkRenderGraph.h"
#include "NKRenderer/Core/NkTextureLibrary.h"
#include "NKRenderer/Materials/NkMaterialCollection.h"
#include "NKRenderer/Mesh/NkMeshSystem.h"
#include "NKRenderer/Tools/Offscreen/NkOffscreenTarget.h"
#include "NKRenderer/Tools/Render2D/NkRender2D.h"
#include "NKRenderer/Tools/Render3D/NkRender3D.h"

#include "NKXR/NKXR.h"
#include "NKTime/NkChrono.h"

#include "piece/Piece.h"
#include "interaction/Interaction.h"
#include "interface/InterfaceVR.h"
#include "reseau/ReseauVR.h"

using namespace nkentseu;
using namespace nkentseu::renderer;
namespace nkxr = nkentseu::xr;

static void ConfigureAppData(NkAppData &d) { d.appName = "SygnisMakina_VR27"; }
NK_REGISTER_ENTRY_APPDATA_UPDATER(ConfigureAppData)

namespace {

    struct OptionsLancement {
        sygnis::RoleJoueur role = sygnis::RoleJoueur::GUIDE;
        uint16 portLocal = 7777;
        NkString hotePair = "127.0.0.1";
        uint16 portPair = 7778;
        bool portExplicite = false;
        bool pairExplicite = false;
        bool modeStereo = true;
        bool modeOptimise = true;
        bool profilLourd = false;
        bool vsync = true;
        bool predictionActive = true;
        bool autoVisite = false;
        bool audioActif = true;
        bool testPersistance = false;
        bool chargerSauvegarde = true;
        NkString cheminCsvLatence;
        float32 ipdMetres = 0.063f;
        uint64 imagesMax = 0;
    };

    OptionsLancement LireOptions(const NkEntryState &state) {
        OptionsLancement o;
        for (usize i = 0; i < state.args.Size(); ++i) {
            const NkString &arg = state.args[i];
            if (arg == "--guide") {
                o.role = sygnis::RoleJoueur::GUIDE;
            } else if (arg == "--visiteur") {
                o.role = sygnis::RoleJoueur::VISITEUR;
            } else if (arg == "--mono") {
                o.modeStereo = false;
            } else if (arg == "--stereo") {
                o.modeStereo = true;
            } else if (arg == "--sans-optim") {
                o.modeOptimise = false;
            } else if (arg == "--profil-lourd") {
                o.profilLourd = true;
            } else if (arg == "--sans-vsync") {
                o.vsync = false;
            } else if (arg == "--sans-prediction") {
                o.predictionActive = false;
            } else if (arg == "--auto-visite") {
                o.autoVisite = true;
            } else if (arg == "--muet") {
                o.audioActif = false;
            } else if (arg == "--test-persistance") {
                o.testPersistance = true;
            } else if (arg == "--ignorer-sauvegarde") {
                o.chargerSauvegarde = false;
            } else if (arg == "--csv-latence" && i + 1 < state.args.Size()) {
                o.cheminCsvLatence = state.args[++i];
            } else if (arg == "--images" && i + 1 < state.args.Size()) {
                uint64 n = 0;
                if (state.args[++i].ToUInt64(n)) o.imagesMax = n;
            } else if (arg == "--ipd" && i + 1 < state.args.Size()) {
                float32 v = 0.063f;
                if (state.args[++i].ToFloat(v)) o.ipdMetres = math::NkClamp(v, 0.045f, 0.080f);
            } else if (arg == "--port" && i + 1 < state.args.Size()) {
                uint32 p = 0;
                if (state.args[++i].ToUInt(p) && p > 0 && p < 65536) {
                    o.portLocal = (uint16)p;
                    o.portExplicite = true;
                }
            } else if (arg == "--pair" && i + 1 < state.args.Size()) {
                const NkString cible = state.args[++i];
                const usize deuxPts = cible.Find(':');
                if (deuxPts != NkString::npos) {
                    o.hotePair = cible.SubStr(0, deuxPts);
                    uint32 p = 0;
                    if (cible.SubStr(deuxPts + 1).ToUInt(p) && p > 0 && p < 65536) {
                        o.portPair = (uint16)p;
                        o.pairExplicite = true;
                    }
                } else {
                    o.hotePair = cible;
                    o.pairExplicite = true;
                }
            }
        }

        if (!o.portExplicite) {
            o.portLocal = (o.role == sygnis::RoleJoueur::GUIDE) ? 7777 : 7778;
        }
        if (!o.pairExplicite) {
            o.portPair = (o.role == sygnis::RoleJoueur::GUIDE) ? 7778 : 7777;
        }
        return o;
    }

    NkVec3f TournerAutourY(const NkVec3f &v, float32 rad) {
        const float32 c = math::NkCos(rad);
        const float32 s = math::NkSin(rad);
        return { v.x * c + v.z * s, v.y, -v.x * s + v.z * c };
    }

    NkQuatf QuaternionAutourY(float32 rad) {
        const float32 demi = rad * 0.5f;
        return NkQuatf(0.f, math::NkSin(demi), 0.f, math::NkCos(demi));
    }

} // namespace

int nkmain(const NkEntryState &state) {
    OptionsLancement opts = LireOptions(state);

    // Banc autonome S5 : verifie sauvegarde atomique, rechargement et refus de fichier corrompu
    if (opts.testPersistance) {
        sygnis::PieceInfirmerie pieceTest;
        pieceTest.Initialiser("data/objets.txt");
        const bool ok = pieceTest.TesterPersistance("data/agencement_test.txt",
                                                    "data/agencement_corrompu_test.txt");
        return ok ? 0 : 7;
    }

    NkWindowConfig wcfg;
    wcfg.title = (opts.role == sygnis::RoleJoueur::GUIDE)
        ? "SygnisMakina VR-27 - Poste GUIDE (Infirmerie 1:1)"
        : "SygnisMakina VR-27 - Poste VISITEUR (Delegue)";
    wcfg.width = 1120;
    wcfg.height = 560;
    wcfg.centered = true;
    wcfg.vsync = opts.vsync;
    NkWindow fenetre(wcfg);
    if (!fenetre.IsValid()) {
        logger.Errorf("[SygnisMakina] echec d'ouverture de la fenetre\n");
        return 1;
    }

    // 1. Session XR (simulateur par defaut ; NK_XR_BACKEND=openxr pour un casque)
    nkxr::NkXrSessionDesc xd;
    xd.window = &fenetre;
    xd.ipdMeters = opts.ipdMetres;
    nkxr::NkXrApplyEnvOverrides(xd);
    nkxr::NkXrSession *session = nkxr::NkXrSession::Create(xd);
    if (session == nullptr) {
        logger.Errorf("[SygnisMakina] session NKXR refusee\n");
        return 2;
    }

    // 2. Peripherique graphique RHI (auto-detection ou NK_GFX_BACKEND=vulkan|opengl|dx11|dx12)
    NkDeviceInitInfo devInit{};
    devInit.surface = fenetre.GetSurfaceDesc();
    devInit.width = fenetre.GetSize().x;
    devInit.height = fenetre.GetSize().y;
    NkIDevice *device = NkDeviceFactory::CreateAutoDetect(devInit);
    if (device == nullptr) {
        logger.Errorf("[SygnisMakina] aucune API graphique disponible\n");
        nkxr::NkXrSession::Destroy(session);
        return 3;
    }

    // 3. Renderer 2D/Texte de la fenetre + deux cibles 3D hors ecran (une par oeil, sans reconstruire le graphe)
    NkRenderer *rEcran = NkRenderer::Create(device, NkRendererConfig::For2D(devInit.api, devInit.width, devInit.height));
    if (rEcran == nullptr || !rEcran->Initialize()) {
        logger.Errorf("[SygnisMakina] echec d'initialisation du renderer d'ecran\n");
        nkxr::NkXrSession::Destroy(session);
        NkDeviceFactory::Destroy(device);
        return 4;
    }
    if (!opts.vsync) {
        rEcran->SetFrameRateCap(0.f);
    }

    const uint32 largOeil = devInit.width / 2;
    const uint32 hautOeil = (devInit.height > 46) ? (devInit.height - 46) : devInit.height;

    NkOffscreenTarget *ciblesOeil[nkxr::NK_XR_EYE_COUNT] = { nullptr, nullptr };
    NkRenderer *rSceneOeil[nkxr::NK_XR_EYE_COUNT] = { nullptr, nullptr };

    for (uint32 oeil = 0; oeil < nkxr::NK_XR_EYE_COUNT; ++oeil) {
        NkOffscreenDesc od;
        od.width = largOeil;
        od.height = hautOeil;
        od.hasDepth = true;
        od.hdr = false;
        od.colorFmt = NkGPUFormat::NK_RGBA8_UNORM;
        od.readable = true;
        od.readback = false;
        od.name = (oeil == 0) ? "Infirmerie_OeilGauche" : "Infirmerie_OeilDroit";
        ciblesOeil[oeil] = rEcran->CreateOffscreen(od);

        NkRendererConfig cfg3d = opts.profilLourd
            ? NkRendererConfig::ForGame(devInit.api, largOeil, hautOeil)
            : NkRendererConfig::ForMobile(devInit.api, largOeil, hautOeil);
        cfg3d.shadow.enabled = false;
        cfg3d.Disable(NK_SS_RENDER2D);
        cfg3d.Disable(NK_SS_TEXT);
        cfg3d.Disable(NK_SS_OVERLAY);
        if (!opts.profilLourd) {
            cfg3d.subsystems = NK_SS_RENDER3D | NK_SS_OFFSCREEN;
        } else {
            cfg3d.Enable(NK_SS_OFFSCREEN);
        }
        rSceneOeil[oeil] = NkRenderer::Create(device, cfg3d);
        if (ciblesOeil[oeil] == nullptr || rSceneOeil[oeil] == nullptr || !rSceneOeil[oeil]->Initialize()) {
            logger.Errorf("[SygnisMakina] echec d'initialisation de la cible 3D de l'oeil %u\n", oeil);
            for (uint32 k = 0; k < nkxr::NK_XR_EYE_COUNT; ++k) {
                if (rSceneOeil[k]) NkRenderer::Destroy(rSceneOeil[k]);
                if (ciblesOeil[k]) rEcran->DestroyOffscreen(ciblesOeil[k]);
            }
            NkRenderer::Destroy(rEcran);
            nkxr::NkXrSession::Destroy(session);
            NkDeviceFactory::Destroy(device);
            return 5;
        }
        rSceneOeil[oeil]->SetFinalColorTarget(
            rEcran->GetTextures()->GetRHIHandle(ciblesOeil[oeil]->GetColorResult()));
    }

    logger.Infof("[SygnisMakina] API=%s | XR=%s | role=%s | stereo=%s | optim=%s | vsync=%s\n",
                 NkGraphicsApiName(devInit.api),
                 session->GetSystemInfo().systemName,
                 opts.role == sygnis::RoleJoueur::GUIDE ? "GUIDE" : "VISITEUR",
                 opts.modeStereo ? "OUI" : "NON(MONO)",
                 opts.modeOptimise ? "OUI" : "NON",
                 opts.vsync ? "OUI" : "NON");

    // 4. Initialisation des 4 modules metier VR-27
    sygnis::PieceInfirmerie piece;
    piece.Initialiser("data/objets.txt");
    if (opts.chargerSauvegarde) {
        (void)piece.RechargerAgencement("data/agencement.txt");
    }

    sygnis::SystemeInteraction interaction;
    interaction.Initialiser(session, piece, opts.role, "data/questions.txt");

    sygnis::SystemeInterfaceVR interfaceVR;
    interfaceVR.Initialiser(rEcran->GetTextRenderer(), opts.audioActif);

    sygnis::GestionnaireReseauVR reseau;
    reseau.Initialiser(opts.role, opts.portLocal, opts.hotePair.CStr(), opts.portPair);
    if (!opts.cheminCsvLatence.Empty()) {
        reseau.ActiverExportCsvLatence(opts.cheminCsvLatence.CStr());
    }

    // 5. Boucle principale VR chronometree
    nkxr::NkXrView vuesPredites[nkxr::NK_XR_EYE_COUNT]{};
    nkxr::NkXrView vuesMaintenant[nkxr::NK_XR_EYE_COUNT]{};

    float32 ipdCourant = opts.ipdMetres;
    const float32 ipdInitialSession = xd.ipdMeters;
    float32 lacetCransRad = 0.0f;

    uint64 image = 0;
    uint64 vuesLocalisees = 0;
    uint64 cumulSoumis = 0;
    uint64 cumulElimines = 0;
    float64 sommeMs = 0.0;
    float64 minMs = 1e9;
    float64 maxMs = 0.0;
    float64 sommeSoumission3dMs = 0.0;
    float64 minSoumission3dMs = 1e9;
    float64 sommeEcartPredictionMm = 0.0;
    float32 dernierDtMs = 16.6f;

    NkChrono frameChrono;
    NkChrono soumissionChrono;
    NkChrono sessionChrono;
    bool tourne = true;

    while (tourne && fenetre.IsOpen()) {
        bool toucheSelect = false;
        bool toucheGrab = false;
        bool toucheDemarrer = false;

        NkEvent *ev = nullptr;
        while (NkEvents().PollEvent(ev)) {
            if (ev->As<NkWindowCloseEvent>() != nullptr) {
                tourne = false;
            } else if (auto *kp = ev->As<NkKeyPressEvent>()) {
                const NkKey k = kp->GetKey();
                if (k == NkKey::NK_ESCAPE) {
                    tourne = false;
                } else if (k == NkKey::NK_ENTER) {
                    toucheDemarrer = true;
                } else if (k == NkKey::NK_SPACE || k == NkKey::NK_F) {
                    toucheSelect = true;
                } else if (k == NkKey::NK_G) {
                    toucheGrab = true;
                } else if (k == NkKey::NK_Q) {
                    lacetCransRad += 0.5235988f; // +30 degres (rotation par crans confort)
                } else if (k == NkKey::NK_E) {
                    lacetCransRad -= 0.5235988f; // -30 degres
                } else if (k == NkKey::NK_O) {
                    opts.modeOptimise = !opts.modeOptimise;
                } else if (k == NkKey::NK_M) {
                    opts.modeStereo = !opts.modeStereo;
                } else if (k == NkKey::NK_P) {
                    opts.predictionActive = !opts.predictionActive;
                } else if (k == NkKey::NK_EQUALS || k == NkKey::NK_NUMPAD_ADD) {
                    ipdCourant = math::NkClamp(ipdCourant + 0.002f, 0.050f, 0.076f);
                } else if (k == NkKey::NK_MINUS || k == NkKey::NK_NUMPAD_SUB) {
                    ipdCourant = math::NkClamp(ipdCourant - 0.002f, 0.050f, 0.076f);
                } else if (k == NkKey::NK_F5) {
                    piece.SauvegarderAgencement("data/agencement.txt");
                } else if (k == NkKey::NK_F9) {
                    piece.RechargerAgencement("data/agencement.txt");
                }
            }
        }

        nkxr::NkXrEvent xe{};
        while (session->PollEvent(xe)) {
            if (xe.type == nkxr::NkXrEventType::NK_XR_EVENT_STATE_CHANGED &&
                xe.state == nkxr::NkXrSessionState::NK_XR_STATE_READY) {
                session->Begin();
            }
        }
        if (!tourne) {
            break;
        }

        const float32 tempsSec = (float32)sessionChrono.Elapsed().ToSeconds();
        const float32 dtSec = dernierDtMs * 0.001f;

        // Mode banc automatise : le Guide lance la partie, le Visiteur balaye la piece et repond aux 7 questions
        NkVec3f dirAutoVisiteur{ 0.f, 0.f, 0.f };
        bool forcerRayonAuto = false;
        if (opts.autoVisite) {
            lacetCransRad = 0.75f * math::NkSin(tempsSec * 1.25f);
            if (opts.role == sygnis::RoleJoueur::GUIDE && image == 20) {
                toucheDemarrer = true;
            }
            if (opts.role == sygnis::RoleJoueur::VISITEUR &&
                interaction.EtatQuiz().phase == sygnis::PhaseQuiz::EN_COURS &&
                (image % 18 == 0)) {
                const uint32 numQ = interaction.EtatQuiz().numeroQuestion;
                int32 idxVise = interaction.EtatQuiz().indexObjetCible;
                // Sur la question 3, on vise volontairement un autre objet pour verifier le marquage des manques
                if (numQ == 3 && piece.Objets().Size() > 6) {
                    idxVise = (idxVise == 6) ? 7 : 6;
                }
                if (idxVise >= 0 && (usize)idxVise < piece.Objets().Size()) {
                    const auto &cibleObj = piece.Objets()[(usize)idxVise];
                    const NkVec3f centreCible = {
                        cibleObj.posBase.x,
                        cibleObj.posBase.y + cibleObj.taille.y * 0.5f,
                        cibleObj.posBase.z
                    };
                    const NkVec3f orig = interaction.OrigineRayon();
                    const NkVec3f diff = centreCible - orig;
                    const float32 len = math::NkSqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
                    if (len > 0.05f) {
                        dirAutoVisiteur = { diff.x / len, diff.y / len, diff.z / len };
                        lacetCransRad = math::NkAtan2(-dirAutoVisiteur.x, -dirAutoVisiteur.z);
                        forcerRayonAuto = true;
                        toucheSelect = true;
                    }
                }
            }
        }

        bool vuesOk = false;
        nkxr::NkXrFrameState fs{};
        const bool xrImage = session->WaitFrame(fs);
        const nkxr::NkXrTime instantMaintenant = nkxr::NkXrSession::Now();
        if (xrImage) {
            session->BeginFrame();
            const nkxr::NkXrSpace espaceStage(nkxr::NkXrSpaceType::NK_XR_SPACE_STAGE);
            const bool okPred = session->LocateViews(espaceStage, fs.predictedDisplayTime, vuesPredites);
            const bool okNow  = session->LocateViews(espaceStage, instantMaintenant, vuesMaintenant);
            vuesOk = opts.predictionActive ? okPred : okNow;
            if (vuesOk) {
                ++vuesLocalisees;
            }
            if (okPred && okNow && image > 1) {
                const NkVec3f dp = vuesPredites[0].position - vuesMaintenant[0].position;
                sommeEcartPredictionMm += (float64)math::NkSqrt(dp.x * dp.x + dp.y * dp.y + dp.z * dp.z) * 1000.0;
            }
        }

        const nkxr::NkXrView *vuesActives = opts.predictionActive ? vuesPredites : vuesMaintenant;

        // Pose locale de la tete (milieu des deux yeux) sans jamais ecraser les donnees de NKXR
        NkVec3f posTeteLocale{ 0.f, 1.65f, 0.f };
        NkQuatf orientTeteLocale{};
        if (vuesOk) {
            posTeteLocale = (vuesActives[0].position + vuesActives[1].position) * 0.5f;
            orientTeteLocale = vuesActives[0].orientation;
        }

        // Mise a jour UNE SEULE FOIS hors de la boucle des yeux (chapitre 16 : jamais dans la boucle d'oeil)
        (void)soumissionChrono.Reset();
        if (opts.modeOptimise) {
            piece.PreparerCachesImage();
        }
        interaction.MettreAJour(session, piece, posTeteLocale, orientTeteLocale,
                                opts.predictionActive ? fs.predictedDisplayTime : instantMaintenant,
                                dtSec, lacetCransRad, forcerRayonAuto ? false : toucheSelect, toucheGrab, toucheDemarrer);
        if (forcerRayonAuto) {
            interaction.ForcerRayonEtSelection(piece, dirAutoVisiteur, toucheSelect);
        }

        if (opts.modeOptimise) {
            piece.PreparerCachesImage();
        }

        const NkQuatf rotCrans = QuaternionAutourY(lacetCransRad);
        const NkQuatf orientTeteMonde = rotCrans * orientTeteLocale;
        const NkVec3f posTeteTournee = TournerAutourY(posTeteLocale, lacetCransRad);
        const NkVec3f posTeteMonde = posTeteTournee + interaction.DecalageMonde();

        reseau.MettreAJour(piece, interaction, posTeteMonde, orientTeteMonde);

        const NkVec3f avantMonde = orientTeteMonde * NkVec3f{ 0.f, 0.f, -1.f };
        const NkVec3f hautMonde  = orientTeteMonde * NkVec3f{ 0.f, 1.f,  0.f };
        interfaceVR.MettreAJourAudio3D(posTeteMonde, avantMonde, hautMonde, interaction.ConsommerEvenementSonore());

        // Rendu 3D (2 passes en stereo, 1 seule passe en mono pour mesurer le cout exact du 2e oeil)
        sygnis::StatsRenduPiece statsImage{};
        const uint32 nbYeuxRendus = opts.modeStereo ? nkxr::NK_XR_EYE_COUNT : 1u;

        NkVec3f posOeilMonde[nkxr::NK_XR_EYE_COUNT]{};
        NkQuatf orientOeilMonde[nkxr::NK_XR_EYE_COUNT]{};

        if (rEcran->BeginFrame()) {
            NkICommandBuffer *cmd = rEcran->GetCmd();

            if (vuesOk) {
                const float32 deltaDemiIpd = (ipdCourant - ipdInitialSession) * 0.5f;
                const NkVec3f droiteTeteMonde = orientTeteMonde * NkVec3f{ 1.f, 0.f, 0.f };

                for (uint32 oeil = 0; oeil < nbYeuxRendus; ++oeil) {
                    NkRenderer *rs = rSceneOeil[oeil];
                    NkRender3D *r3d = rs->GetRender3D();

                    rs->FlushGraphRebuilds();
                    r3d->ResetFrame();
                    if (auto *mc = rs->GetMaterialCollection()) {
                        mc->Upload();
                    }

                    const float32 signeOeil = (oeil == 0) ? -1.f : 1.f;
                    const NkVec3f posOeilTournee = TournerAutourY(vuesActives[oeil].position, lacetCransRad);
                    posOeilMonde[oeil] = posOeilTournee + interaction.DecalageMonde() + droiteTeteMonde * (signeOeil * deltaDemiIpd);
                    orientOeilMonde[oeil] = rotCrans * vuesActives[oeil].orientation;

                    const NkVec3f dirOeil = orientOeilMonde[oeil] * NkVec3f{ 0.f, 0.f, -1.f };
                    const NkVec3f upOeil  = orientOeilMonde[oeil] * NkVec3f{ 0.f, 1.f,  0.f };

                    NkCamera3DData cd;
                    cd.position = posOeilMonde[oeil];
                    cd.target   = posOeilMonde[oeil] + dirOeil;
                    cd.up       = upOeil;
                    cd.nearPlane = 0.05f;
                    cd.farPlane  = 25.0f;
                    NkCamera3D camOeil(cd);
                    camOeil.SetFovAsym(vuesActives[oeil].fov.angleLeft,
                                       vuesActives[oeil].fov.angleRight,
                                       vuesActives[oeil].fov.angleUp,
                                       vuesActives[oeil].fov.angleDown);

                    sygnis::TroncVueXR troncOeil;
                    troncOeil.posOeil   = posOeilMonde[oeil];
                    troncOeil.invOrient = orientOeilMonde[oeil].Conjugate();
                    troncOeil.tanGauche = math::NkTan(vuesActives[oeil].fov.angleLeft);
                    troncOeil.tanDroite = math::NkTan(vuesActives[oeil].fov.angleRight);
                    troncOeil.tanHaut   = math::NkTan(vuesActives[oeil].fov.angleUp);
                    troncOeil.tanBas    = math::NkTan(vuesActives[oeil].fov.angleDown);
                    troncOeil.proche    = 0.05f;
                    troncOeil.lointain  = 25.0f;

                    NkSceneContext sctx;
                    sctx.camera = camOeil;
                    sctx.time = tempsSec;
                    r3d->SetIBLStrength(0.45f);

                    NkLightDesc plafonnier;
                    plafonnier.type = NkLightType::NK_DIRECTIONAL;
                    plafonnier.direction = { -0.25f, -1.0f, -0.20f };
                    plafonnier.color = { 1.0f, 0.97f, 0.90f };
                    plafonnier.intensity = 2.8f;
                    plafonnier.castShadow = false;
                    sctx.lights.PushBack(plafonnier);

                    NkLightDesc lumiereFenetre;
                    lumiereFenetre.type = NkLightType::NK_DIRECTIONAL;
                    lumiereFenetre.direction = { 0.15f, -0.45f, 0.88f };
                    lumiereFenetre.color = { 0.78f, 0.88f, 1.0f };
                    lumiereFenetre.intensity = 1.15f;
                    lumiereFenetre.castShadow = false;
                    sctx.lights.PushBack(lumiereFenetre);

                    r3d->BeginScene(sctx);
                    NkMeshSystem *meshes = rs->GetMeshSystem();

                    piece.SoumettreOeil(r3d, meshes, troncOeil, opts.modeOptimise,
                                        interaction.ObjetSurvole(), interaction.ObjetSaisi(),
                                        interaction.EtatQuiz().masqueManques, tempsSec, statsImage);
                    interaction.SoumettreRayon3D(r3d, meshes);
                    reseau.SoumettreDeuxiemeTete3D(r3d, meshes, troncOeil, opts.modeOptimise, statsImage);

                    if (auto *graph = rs->GetRenderGraph()) {
                        graph->Execute(cmd);
                    }
                }
            }

            // Affichage cote a cote des deux yeux + panneau spatial 3D + bandeau diagnostic
            sygnis::InfosAffichageHUD hud;
            hud.role = opts.role;
            hud.ipdMetres = ipdCourant;
            hud.msImage = dernierDtMs;
            hud.fps = (dernierDtMs > 0.01f) ? (1000.f / dernierDtMs) : 0.f;
            hud.modeStereo = opts.modeStereo;
            hud.modeOptimise = opts.modeOptimise;
            hud.predictionActive = opts.predictionActive;
            hud.blocsSoumis = statsImage.soumis;
            hud.blocsElimines = statsImage.elimines;
            hud.pairConnecte = reseau.AvatarDistant().actif;
            hud.latenceRttMs = (float32)reseau.Stats().dernierRttMs;
            if (interaction.ObjetSurvole() >= 0) {
                hud.nomObjetSurvole = piece.Objets()[(usize)interaction.ObjetSurvole()].nom;
            }

            if (auto *r2d = rEcran->GetRender2D()) {
                for (uint32 oeil = 0; oeil < nkxr::NK_XR_EYE_COUNT; ++oeil) {
                    const NkRectF zone = { (float32)(oeil * largOeil), 0.f, (float32)largOeil, (float32)hautOeil };
                    const uint32 idxSource = opts.modeStereo ? oeil : 0u;
                    if (vuesOk) {
                        r2d->DrawOffscreen(zone, ciblesOeil[idxSource]->GetColorResult());
                        interfaceVR.DessinerPanneauDansOeil(
                            r2d, rEcran->GetTextRenderer(), zone,
                            posOeilMonde[idxSource], orientOeilMonde[idxSource],
                            vuesActives[idxSource].fov, interaction.EtatQuiz(), hud);
                    } else {
                        r2d->FillRect(zone, { 0.15f, 0.05f, 0.05f, 1.f });
                    }
                    r2d->DrawRect(zone, { 0.32f, 0.36f, 0.42f, 1.f }, 1.f);
                }
                interfaceVR.DessinerBandeauSimulateur(
                    r2d, rEcran->GetTextRenderer(), devInit.width, devInit.height,
                    interaction.EtatQuiz(), hud);
            }

            const float64 cpu3dMs = soumissionChrono.Elapsed().ToMilliseconds();
            if (image > 1) {
                sommeSoumission3dMs += cpu3dMs;
                if (cpu3dMs < minSoumission3dMs) minSoumission3dMs = cpu3dMs;
            }

            reseau.PomperMessagesRapides(piece, interaction);
            rEcran->Present();
            reseau.PomperMessagesRapides(piece, interaction);
            rEcran->EndFrame();
        }

        if (xrImage) {
            nkxr::NkXrFrameEndInfo fe{};
            fe.displayTime = fs.predictedDisplayTime;
            session->EndFrame(fe);
        }

        ++image;
        const float64 dtMs = frameChrono.Reset().ToMilliseconds();
        dernierDtMs = (float32)dtMs;
        if (image > 1) {
            sommeMs += dtMs;
            if (dtMs < minMs) minMs = dtMs;
            if (dtMs > maxMs) maxMs = dtMs;
            cumulSoumis += statsImage.soumis;
            cumulElimines += statsImage.elimines;
        }

        if (opts.imagesMax != 0 && image >= opts.imagesMax) {
            tourne = false;
        }
    }

    if (image > 1) {
        const uint64 n = image - 1;
        const float64 moyMs = sommeMs / (float64)n;
        const float64 fps = (moyMs > 0.0) ? (1000.0 / moyMs) : 0.0;
        const float64 moySoumis = (float64)cumulSoumis / (float64)n;
        const float64 moyElim = (float64)cumulElimines / (float64)n;
        const float64 ecartPredMoyMm = sommeEcartPredictionMm / (float64)n;
        const float64 moyCpu3dMs = sommeSoumission3dMs / (float64)n;
        reseau.FinaliserStatsRtt();
        const auto &sr = reseau.Stats();

        logger.Infof("[MESURE] images=%llu | cpuRenduMoy=%.3f ms (min=%.3f ms) | totalMoy=%.3f ms (%.1f FPS, min=%.3f, max=%.3f) | soumis/img=%.1f | elimines/img=%.1f | ecartPred=%.3f mm\n",
                     (unsigned long long)n, moyCpu3dMs, minSoumission3dMs, moyMs, fps, minMs, maxMs, moySoumis, moyElim, ecartPredMoyMm);
        logger.Infof("[MESURE_RESEAU] envoyes=%llu | recus=%llu | poses2eTete=%llu | pings=%u | rttN=%u | perte=%.1f%% | rttMed=%.3f ms | rttMoy=%.3f ms | rttMin=%.3f ms | rttMax=%.3f ms | jitter=%.3f ms\n",
                     (unsigned long long)sr.paquetsEnvoyes,
                     (unsigned long long)sr.paquetsRecus,
                     (unsigned long long)sr.posesRecues,
                     sr.pingsEnvoyes,
                     sr.nbMesuresRtt, sr.tauxPertePct,
                     sr.medRttMs, sr.moyRttMs, sr.minRttMs, sr.maxRttMs,
                     sr.jitterMoyMs);
    }

    reseau.Fermer();
    interfaceVR.Arreter();
    for (uint32 k = 0; k < nkxr::NK_XR_EYE_COUNT; ++k) {
        if (rSceneOeil[k]) NkRenderer::Destroy(rSceneOeil[k]);
        if (ciblesOeil[k]) rEcran->DestroyOffscreen(ciblesOeil[k]);
    }
    NkRenderer::Destroy(rEcran);
    nkxr::NkXrSession::Destroy(session);
    NkDeviceFactory::Destroy(device);
    return vuesLocalisees > 0 ? 0 : 6;
}
