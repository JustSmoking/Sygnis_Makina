// =============================================================================
// Projet VR ANI-PJ-4067 : Chambre réelle reconvertie en infirmerie (échelle 1:1)
// Kit : R3D 1.1.0 (NKXR + NKRenderer + NKTime)
//
// Dimensions intérieures estimées (à confirmer au mètre ruban) :
//   Largeur (X)    : 3.20 m (-1.60 m à +1.60 m)
//   Hauteur (Y)    : 2.75 m (sol à 0.00 m, plafond à 2.75 m)
//   Profondeur (Z) : 3.80 m (-1.90 m mur fenêtre à +1.90 m mur porte/lit)
//
// Chaque image :
//   1. NKXR : WaitFrame, BeginFrame, LocateViews (pose + FOV des deux yeux) ;
//   2. NKRenderer : tracé stéréo de la pièce et du mètre virtuel dans chaque moitié ;
//   3. NKXR : EndFrame ;
//   4. NKTime (NkChrono) : mesure du temps d'image en ms (hors 1re image).
//
// Arguments : --images N   (s'arrête seul après N images)
// Variables :
//   NK_XR_BACKEND=openxr                   (pour un vrai casque)
//   NK_XR_SIM_POSE="lacet,tangage,x,y,z"   (ex: 0,0,0,1.65,1.2)
//   NK_GFX_BACKEND=vulkan|opengl|dx11|dx12
// =============================================================================

#include "NKWindow/NKMain.h"
#include "NKWindow/Core/NkWindow.h"
#include "NKWindow/Core/NkWindowConfig.h"
#include "NKEvent/NkEventSystem.h"
#include "NKEvent/NkWindowEvent.h"
#include "NKLogger/NkLog.h"
#include "NKMath/NkFunctions.h"

#include "NKRHI/Core/NkDeviceFactory.h"
#include "NKRenderer/NkRenderer.h"
#include "NKRenderer/Tools/Render2D/NkRender2D.h"

#include "NKXR/NKXR.h"
#include "NKTime/NkChrono.h"

using namespace nkentseu;
using namespace nkentseu::renderer;
namespace nkxr = nkentseu::xr;

static void ConfigureAppData(NkAppData &d) { d.appName = "InfirmerieVR_PJ4067"; }
NK_REGISTER_ENTRY_APPDATA_UPDATER(ConfigureAppData)

namespace {

    // La moitié de fenêtre d'un œil, en pixels.
    struct Panneau {
        float32 x, y, l, h;
    };

    // Le plan proche : un point plus près de l'œil que 5 cm n'est pas projeté.
    constexpr float32 kProche = 0.05f;

    // Dimensions de la chambre en mètres (échelle 1:1)
    namespace Piece {
        constexpr float32 DemiLargeurX    = 1.60f; // Largeur totale : 3.20 m
        constexpr float32 HauteurY        = 2.75f; // Hauteur sous plafond : 2.75 m
        constexpr float32 DemiProfondeurZ = 1.90f; // Profondeur totale : 3.80 m
    }

    // Un point du monde dans le repère de l'œil. Convention OpenXR : l'œil regarde vers -Z, Y vers le haut.
    NkVec3f VersOeil(const nkxr::NkXrView &vue, const NkVec3f &monde) {
        return vue.orientation.Conjugate() * (monde - vue.position);
    }

    // Projette un point du repère de l'œil (devant lui : z <= -kProche) dans le panneau de cet œil.
    NkVec2f Projeter(const nkxr::NkXrView &vue, const Panneau &p, const NkVec3f &local) {
        const float32 tx = local.x / -local.z;
        const float32 ty = local.y / -local.z;
        const float32 gauche = math::NkTan(vue.fov.angleLeft), droite = math::NkTan(vue.fov.angleRight);
        const float32 haut = math::NkTan(vue.fov.angleUp), bas = math::NkTan(vue.fov.angleDown);
        const float32 u = (tx - gauche) / (droite - gauche);
        const float32 v = (haut - ty) / (haut - bas);
        return { p.x + u * p.l, p.y + v * p.h };
    }

    // Garde la partie d'un segment d'écran qui tombe dans le panneau (Liang-Barsky).
    bool CouperAuPanneau(const Panneau &p, NkVec2f &a, NkVec2f &b) {
        const float32 dx = b.x - a.x, dy = b.y - a.y;
        const float32 pk[4] = { -dx, dx, -dy, dy };
        const float32 qk[4] = { a.x - p.x, p.x + p.l - a.x, a.y - p.y, p.y + p.h - a.y };
        float32 t0 = 0.f, t1 = 1.f;
        for (int32 i = 0; i < 4; ++i) {
            if (pk[i] == 0.f) {
                if (qk[i] < 0.f) return false;
                continue;
            }
            const float32 t = qk[i] / pk[i];
            if (pk[i] < 0.f) {
                if (t > t1) return false;
                if (t > t0) t0 = t;
            } else {
                if (t < t0) return false;
                if (t < t1) t1 = t;
            }
        }
        const NkVec2f debut = { a.x + dx * t0, a.y + dy * t0 };
        b = { a.x + dx * t1, a.y + dy * t1 };
        a = debut;
        return true;
    }

    // Trace un segment 3D coupé au plan proche puis au panneau de l'œil.
    void Segment(NkRender2D *r2d, const nkxr::NkXrView &vue, const Panneau &p,
                 const NkVec3f &a, const NkVec3f &b, const NkVec4f &couleur, float32 epaisseur = 2.f) {
        NkVec3f la = VersOeil(vue, a), lb = VersOeil(vue, b);
        const bool aDevant = la.z <= -kProche, bDevant = lb.z <= -kProche;
        if (!aDevant && !bDevant) return;
        if (!aDevant || !bDevant) {
            const float32 t = (-kProche - la.z) / (lb.z - la.z);
            const NkVec3f coupe = { la.x + (lb.x - la.x) * t, la.y + (lb.y - la.y) * t, -kProche };
            if (!aDevant) la = coupe;
            else lb = coupe;
        }
        NkVec2f ea = Projeter(vue, p, la), eb = Projeter(vue, p, lb);
        if (CouperAuPanneau(p, ea, eb)) r2d->DrawLine(ea, eb, couleur, epaisseur);
    }

    // Trace les 12 arêtes d'un pavé droit 3D aux cotes exactes (en mètres).
    void Boite(NkRender2D *r2d, const nkxr::NkXrView &vue, const Panneau &p,
               float32 x0, float32 x1, float32 y0, float32 y1, float32 z0, float32 z1,
               const NkVec4f &couleur, float32 epaisseur = 2.f) {
        const NkVec3f c[8] = {
            { x0, y0, z0 }, { x1, y0, z0 }, { x1, y1, z0 }, { x0, y1, z0 },
            { x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 }
        };
        const int32 aretes[12][2] = {
            { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
            { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
            { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
        };
        for (int32 a = 0; a < 12; ++a) {
            Segment(r2d, vue, p, c[aretes[a][0]], c[aretes[a][1]], couleur, epaisseur);
        }
    }

    // Ce que voit un œil : la chambre réelle à l'échelle 1:1 et ses repères d'infirmerie.
    void DessinerOeil(NkRender2D *r2d, const nkxr::NkXrView &vue, const Panneau &p) {
        // Fond sombre de la moitié d'écran
        r2d->FillRect({ p.x, p.y, p.l, p.h }, { 0.06f, 0.07f, 0.10f, 1.f });

        const float32 hx = Piece::DemiLargeurX;
        const float32 hy = Piece::HauteurY;
        const float32 hz = Piece::DemiProfondeurZ;

        // Grille légère au sol (espacement 0.50 m) pour visualiser l'échelle
        const NkVec4f couleurGrille = { 0.22f, 0.24f, 0.28f, 1.f };
        for (float32 x = -hx; x <= hx + 0.01f; x += 0.5f) {
            Segment(r2d, vue, p, { x, 0.f, -hz }, { x, 0.f, hz }, couleurGrille, 1.f);
        }
        for (float32 z = -hz; z <= hz + 0.01f; z += 0.5f) {
            Segment(r2d, vue, p, { -hx, 0.f, z }, { hx, 0.f, z }, couleurGrille, 1.f);
        }

        // 1. Enveloppe de la pièce (murs, sol, plafond) en gris clair
        Boite(r2d, vue, p, -hx, hx, 0.f, hy, -hz, hz, { 0.78f, 0.80f, 0.85f, 1.f }, 2.f);

        // 2. Fenêtre sur le mur Nord (Z = -hz) : 1.20 m × 1.10 m, allège à 0.95 m (bleu ciel)
        Boite(r2d, vue, p, -0.60f, 0.60f, 0.95f, 2.05f, -hz, -hz + 0.05f, { 0.35f, 0.70f, 0.95f, 1.f }, 2.5f);

        // 3. Porte sur le mur Sud (Z = +hz) : 0.80 m × 2.00 m (marron bois)
        Boite(r2d, vue, p, -1.35f, -0.55f, 0.f, 2.00f, hz - 0.05f, hz, { 0.70f, 0.45f, 0.25f, 1.f }, 2.5f);

        // 4. Mètre virtuel de 1.00 m EXACT posé au sol devant le regard (jaune vif)
        Boite(r2d, vue, p, -0.50f, 0.50f, 0.f, 0.04f, -1.00f, -0.95f, { 0.95f, 0.85f, 0.15f, 1.f }, 3.f);

        // 5. Repère du lit (futur lit d'examen : 1.40 × 1.90 × 0.50 m, adossé au mur du fond à droite)
        Boite(r2d, vue, p, 0.20f, hx, 0.f, 0.50f, 0.00f, hz, { 0.95f, 0.55f, 0.20f, 1.f }, 2.f);

        // 6. Repère du placard encastré (0.55 × 1.50 × 2.65 m, contre le mur gauche)
        Boite(r2d, vue, p, -hx, -hx + 0.55f, 0.f, 2.65f, -0.50f, 1.00f, { 0.50f, 0.80f, 0.45f, 1.f }, 2.f);

        // 7. Repère du bureau PC (0.75 × 0.50 × 0.75 m, angle fenêtre/mur droit)
        Boite(r2d, vue, p, hx - 0.75f, hx, 0.f, 0.75f, -hz, -hz + 0.50f, { 0.80f, 0.50f, 0.90f, 1.f }, 2.f);

        // 8. Repère de la petite table (0.60 × 0.45 × 0.65 m, devant la fenêtre)
        Boite(r2d, vue, p, 0.10f, 0.70f, 0.f, 0.65f, -hz + 0.20f, -hz + 0.65f, { 0.90f, 0.90f, 0.90f, 1.f }, 2.f);

        // 9. Repère de la chaise (0.45 × 0.45 × 0.90 m)
        Boite(r2d, vue, p, -0.45f, 0.00f, 0.f, 0.90f, -hz + 0.40f, -hz + 0.85f, { 0.85f, 0.40f, 0.40f, 1.f }, 2.f);

        // Cadre de séparation de l'œil
        r2d->DrawRect({ p.x, p.y, p.l, p.h }, { 0.5f, 0.5f, 0.55f, 1.f }, 1.f);
    }

    uint64 LireImages(const NkEntryState &state) {
        for (usize i = 0; i + 1 < state.args.Size(); ++i) {
            uint64 n = 0;
            if (state.args[i] == "--images" && state.args[i + 1].ToUInt64(n)) return n;
        }
        return 0;
    }

} // namespace

int nkmain(const NkEntryState &state) {
    const uint64 imagesMax = LireImages(state);

    NkWindowConfig cfg;
    cfg.title = "Infirmerie VR (PJ-4067) - Echelle 1:1";
    cfg.width = 960;
    cfg.height = 480;
    cfg.centered = true;
    cfg.vsync = true;
    NkWindow fenetre(cfg);
    if (!fenetre.IsValid()) {
        logger.Errorf("[InfirmerieVR] la fenetre n'a pas pu s'ouvrir\n");
        return 1;
    }

    // La session XR : simulateur par défaut ; NK_XR_BACKEND=openxr pour un casque.
    nkxr::NkXrSessionDesc xd;
    xd.window = &fenetre;
    nkxr::NkXrApplyEnvOverrides(xd);
    nkxr::NkXrSession *session = nkxr::NkXrSession::Create(xd);
    if (session == nullptr) {
        logger.Errorf("[InfirmerieVR] la session XR a ete refusee\n");
        return 2;
    }

    NkDeviceInitInfo devInit{};
    devInit.surface = fenetre.GetSurfaceDesc();
    devInit.width = fenetre.GetSize().x;
    devInit.height = fenetre.GetSize().y;
    NkIDevice *device = NkDeviceFactory::CreateAutoDetect(devInit);
    if (device == nullptr) {
        logger.Errorf("[InfirmerieVR] aucune API graphique disponible\n");
        nkxr::NkXrSession::Destroy(session);
        return 3;
    }

    NkRenderer *rEcran = NkRenderer::Create(device, NkRendererConfig::For2D(devInit.api, devInit.width, devInit.height));
    if (rEcran == nullptr || !rEcran->Initialize()) {
        logger.Errorf("[InfirmerieVR] le renderer n'a pas pu s'initialiser\n");
        nkxr::NkXrSession::Destroy(session);
        NkDeviceFactory::Destroy(device);
        return 4;
    }

    logger.Infof("[InfirmerieVR] API graphique : %s ; systeme XR : %s\n",
                 NkGraphicsApiName(devInit.api),
                 session->GetSystemInfo().systemName);

    const float32 demi = (float32)devInit.width * 0.5f;
    const Panneau panneaux[nkxr::NK_XR_EYE_COUNT] = {
        { 0.f, 0.f, demi, (float32)devInit.height },
        { demi, 0.f, demi, (float32)devInit.height }
    };
    nkxr::NkXrView vues[nkxr::NK_XR_EYE_COUNT];
    uint64 image = 0, vuesLocalisees = 0;
    bool tourne = true;

    NkChrono frameChrono;
    float64 sommeMs = 0.0;
    float64 minMs = 1e9;
    float64 maxMs = 0.0;

    while (tourne && fenetre.IsOpen()) {
        NkEvent *ev = nullptr;
        while (NkEvents().PollEvent(ev)) {
            if (ev->As<NkWindowCloseEvent>() != nullptr) tourne = false;
        }
        nkxr::NkXrEvent xe;
        while (session->PollEvent(xe)) {
            if (xe.type == nkxr::NkXrEventType::NK_XR_EVENT_STATE_CHANGED &&
                xe.state == nkxr::NkXrSessionState::NK_XR_STATE_READY)
                session->Begin();
        }
        if (!tourne) break;

        bool vuesOk = false;
        nkxr::NkXrFrameState fs;
        const bool xrImage = session->WaitFrame(fs);
        if (xrImage) {
            session->BeginFrame();
            const nkxr::NkXrSpace scene(nkxr::NkXrSpaceType::NK_XR_SPACE_STAGE);
            vuesOk = session->LocateViews(scene, fs.predictedDisplayTime, vues);
            if (vuesOk) ++vuesLocalisees;
        }

        if (rEcran->BeginFrame()) {
            if (auto *r2d = rEcran->GetRender2D()) {
                for (uint32 oeil = 0; oeil < nkxr::NK_XR_EYE_COUNT; ++oeil) {
                    if (vuesOk)
                        DessinerOeil(r2d, vues[oeil], panneaux[oeil]);
                    else
                        r2d->FillRect({ panneaux[oeil].x, panneaux[oeil].y, panneaux[oeil].l, panneaux[oeil].h },
                                      { 0.2f, 0.05f, 0.05f, 1.f });
                }
            }
            rEcran->Present(); // Present AVANT EndFrame
            rEcran->EndFrame();
        }

        if (xrImage) {
            nkxr::NkXrFrameEndInfo fe;
            fe.displayTime = fs.predictedDisplayTime;
            session->EndFrame(fe);
        }

        ++image;
        const float64 dtMs = frameChrono.Reset().ToMilliseconds();
        if (image > 1) { // On ignore la 1re image (gonflée par l'initialisation)
            sommeMs += dtMs;
            if (dtMs < minMs) minMs = dtMs;
            if (dtMs > maxMs) maxMs = dtMs;
        }

        if (imagesMax != 0 && image >= imagesMax) tourne = false;
    }

    if (image > 1) {
        const uint64 n = image - 1;
        const float64 moyMs = sommeMs / (float64)n;
        const float64 fps = (moyMs > 0.0) ? (1000.0 / moyMs) : 0.0;
        logger.Infof("[InfirmerieVR] %llu images mesurees | moy: %.3f ms (%.1f FPS) | min: %.3f ms | max: %.3f ms\n",
                     (unsigned long long)n, moyMs, fps, minMs, maxMs);
    }

    logger.Infof("[InfirmerieVR] %llu images total, vues localisees : %llu\n",
                 (unsigned long long)image,
                 (unsigned long long)vuesLocalisees);

    nkxr::NkXrSession::Destroy(session);
    NkRenderer::Destroy(rEcran);
    NkDeviceFactory::Destroy(device);
    return vuesLocalisees > 0 ? 0 : 5;
}
