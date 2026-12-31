#pragma once
// =============================================================================
// src/reseau/ReseauVR.h — Synchronisation UDP non-bloquante (NKNetwork) des
// deux tetes (Guide + Visiteur), arbitrage VR-27 et mesure de latence RTT.
// =============================================================================

#include "piece/Piece.h"
#include "interaction/Interaction.h"
#include "NKNetwork/Transport/NkSocket.h"
#include "NKTime/NkChrono.h"

namespace sygnis {

    struct EtatAvatarDistant {
        bool actif = false;
        RoleJoueur role = RoleJoueur::VISITEUR;
        nkentseu::math::NkVec3f posTete{ 0.f, 1.65f, 0.f };
        nkentseu::math::NkQuatf orientTete{};
        nkentseu::math::NkVec3f origRayon{ 0.f, 1.45f, 0.f };
        nkentseu::math::NkVec3f dirRayon{ 0.f, 0.f, -1.f };
        nkentseu::float32 longueurRayon = 2.0f;
        nkentseu::float64 ageDernierPaquetMs = 0.0;
    };

    struct StatsReseauVR {
        nkentseu::uint64 paquetsEnvoyes = 0;
        nkentseu::uint64 paquetsRecus = 0;
        nkentseu::uint64 posesRecues = 0;
        nkentseu::uint32 pingsEnvoyes = 0;
        nkentseu::uint32 nbMesuresRtt = 0;
        nkentseu::float64 dernierRttMs = 0.0;
        nkentseu::float64 minRttMs = 0.0;
        nkentseu::float64 moyRttMs = 0.0;
        nkentseu::float64 medRttMs = 0.0;
        nkentseu::float64 maxRttMs = 0.0;
        nkentseu::float64 jitterMoyMs = 0.0;
        nkentseu::float64 tauxPertePct = 0.0;
    };

    class GestionnaireReseauVR {
    public:
        bool Initialiser(RoleJoueur role,
                         nkentseu::uint16 portLocal,
                         const char *hotePair,
                         nkentseu::uint16 portPair);
        void Fermer();
        void FinaliserStatsRtt();
        void ActiverExportCsvLatence(const char *cheminCsv);

        void MettreAJour(PieceInfirmerie &piece,
                         SystemeInteraction &interaction,
                         const nkentseu::math::NkVec3f &posTeteMonde,
                         const nkentseu::math::NkQuatf &orientTeteMonde);

        // Sonde rapide non-bloquante pour repondre aux PING sans attendre Present()
        void PomperMessagesRapides(PieceInfirmerie &piece, SystemeInteraction &interaction) {
            if (mOuvert) RecevoirPaquets(piece, interaction);
        }

        void SoumettreDeuxiemeTete3D(nkentseu::renderer::NkRender3D *r3d,
                                     nkentseu::renderer::NkMeshSystem *meshes,
                                     const TroncVueXR &tronc,
                                     bool modeOptimise,
                                     StatsRenduPiece &stats) const;

        bool EstOuvert() const { return mOuvert; }
        const EtatAvatarDistant &AvatarDistant() const { return mDistant; }
        const StatsReseauVR &Stats() const { return mStats; }

    private:
        void RecevoirPaquets(PieceInfirmerie &piece, SystemeInteraction &interaction);
        void EnvoyerPoseLocale(const nkentseu::math::NkVec3f &posTeteMonde,
                               const nkentseu::math::NkQuatf &orientTeteMonde,
                               const SystemeInteraction &interaction);
        void EnvoyerPing();
        void EnvoyerEtatQuiz(const EtatQuizPartage &quiz);
        void EnvoyerClicVisiteur(const DemandeClicVisiteur &clic);
        void EnvoyerObjetDeplace(nkentseu::int32 indexObjet, const nkentseu::math::NkVec3f &posBase);

        bool mPlateformeInit = false;
        bool mOuvert = false;
        RoleJoueur mRole = RoleJoueur::GUIDE;

        nkentseu::net::NkSocket mSocket;
        nkentseu::net::NkAddress mAdressePair;

        nkentseu::NkChrono mHorlogeLocale;
        nkentseu::float64 mDernierEnvoiPingMs = 0.0;
        nkentseu::float64 mDernierEnvoiQuizMs = 0.0;
        nkentseu::float64 mInstantDerniereReceptionMs = -1e9;

        nkentseu::uint32 mSeqPoseEnvoi = 0;
        nkentseu::uint32 mDernierSeqPoseRecu = 0;
        nkentseu::uint32 mDernierSeqClicTraite = 0;

        DemandeClicVisiteur mClicAExpedier{};
        nkentseu::uint32 mReemissionsClicRestantes = 0;
        nkentseu::float64 mProchaineReemissionClicMs = 0.0;

        EtatAvatarDistant mDistant{};
        StatsReseauVR mStats{};
        nkentseu::float64 mSommeRttMs = 0.0;
        nkentseu::float64 mSommeJitterMs = 0.0;
        nkentseu::float64 mRttPrecedentMs = -1.0;
        nkentseu::NkVector<nkentseu::float64> mEchantillonsRttMs;
        nkentseu::NkString mCheminCsvLatence;
    };

} // namespace sygnis
