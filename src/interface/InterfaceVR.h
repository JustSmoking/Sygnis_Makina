#pragma once
// =============================================================================
// src/interface/InterfaceVR.h — Panneau spatial 3D lisible par oeil et son 3D
// place dans l'infirmerie via NKAudio (HRTF synthetique).
// =============================================================================

#include "piece/Piece.h"
#include "interaction/Interaction.h"
#include "NKCore/NkAtomic.h"
#include "NKAudio/NkAudio.h"
#include "NKRenderer/Tools/Render2D/NkRender2D.h"
#include "NKRenderer/Tools/Text/NkTextRenderer.h"

namespace sygnis {

    struct InfosAffichageHUD {
        RoleJoueur role = RoleJoueur::GUIDE;
        nkentseu::float32 ipdMetres = 0.063f;
        nkentseu::float32 fps = 60.f;
        nkentseu::float32 msImage = 16.6f;
        bool modeStereo = true;
        bool modeOptimise = true;
        bool predictionActive = true;
        nkentseu::uint32 blocsSoumis = 0;
        nkentseu::uint32 blocsElimines = 0;
        bool pairConnecte = false;
        nkentseu::float32 latenceRttMs = 0.f;
        nkentseu::NkString nomObjetSurvole;
    };

    class SystemeInterfaceVR {
    public:
        bool Initialiser(nkentseu::renderer::NkTextRenderer *texte, bool activerAudio);
        void Arreter();

        void MettreAJourAudio3D(const nkentseu::math::NkVec3f &posTeteMonde,
                                const nkentseu::math::NkVec3f &avantTete,
                                const nkentseu::math::NkVec3f &hautTete,
                                nkentseu::uint8 evenementQuiz);

        // Dessine le texte projete sur le panneau mural 3D dans la moitie d'ecran d'un oeil.
        void DessinerPanneauDansOeil(nkentseu::renderer::NkRender2D *r2d,
                                     nkentseu::renderer::NkTextRenderer *txt,
                                     const nkentseu::renderer::NkRectF &zoneOeil,
                                     const nkentseu::math::NkVec3f &posOeilMonde,
                                     const nkentseu::math::NkQuatf &orientOeilMonde,
                                     const nkentseu::xr::NkXrFov &fovOeil,
                                     const EtatQuizPartage &quiz,
                                     const InfosAffichageHUD &hud) const;

        // Bandeau de diagnostic sobre en bas de la fenetre simulateur
        void DessinerBandeauSimulateur(nkentseu::renderer::NkRender2D *r2d,
                                       nkentseu::renderer::NkTextRenderer *txt,
                                       nkentseu::uint32 largeurFenetre,
                                       nkentseu::uint32 hauteurFenetre,
                                       const EtatQuizPartage &quiz,
                                       const InfosAffichageHUD &hud) const;

    private:
        nkentseu::renderer::NkFontHandle mPolice{};
        bool mAudioActif = false;
        nkentseu::audio::AudioHandle mVoixBalise{};
        nkentseu::NkAtomic<nkentseu::int32> mSignalFeedback{ 0 }; // 0=neutre, 1=juste, 2=manque
    };

} // namespace sygnis
