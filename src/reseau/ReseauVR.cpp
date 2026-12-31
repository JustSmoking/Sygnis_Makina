// =============================================================================
// src/reseau/ReseauVR.cpp — Protocole UDP NKNetwork (2 tetes + quiz + RTT)
// =============================================================================

#include "reseau/ReseauVR.h"

#include "NKFileSystem/NkFile.h"
#include "NKLogger/NkLog.h"
#include "NKMath/NkFunctions.h"
#include <cstdio>
#include <cstring>

using namespace nkentseu;
using namespace nkentseu::renderer;

namespace sygnis {

    namespace {

        constexpr uint32 kMagiqueSygnis = 0x34475953u; // "SYG4"

        enum TypePaquet : uint8 {
            PKT_POSE_TETE     = 1,
            PKT_PING          = 2,
            PKT_PONG          = 3,
            PKT_ETAT_QUIZ     = 4,
            PKT_CLIC_VISITEUR = 5,
            PKT_OBJET_DEPLACE = 6
        };

#pragma pack(push, 1)
        struct EntetePaquet {
            uint32 magique = kMagiqueSygnis;
            uint8 type = 0;
            uint8 roleEmetteur = 0;
            uint16 reserve = 0;
            uint32 seq = 0;
        };

        struct PaquetPose {
            EntetePaquet h;
            float32 tx, ty, tz;
            float32 qx, qy, qz, qw;
            float32 rx, ry, rz;
            float32 dx, dy, dz;
            float32 longueurRayon;
        };

        struct PaquetPingPong {
            EntetePaquet h;
            float64 instantEmetteurMs;
        };

        struct PaquetQuiz {
            EntetePaquet h;
            uint8 phase;
            uint8 dernierVerdict;
            uint16 reserve2;
            uint32 numeroQuestion;
            uint32 totalQuestions;
            int32 indexObjetCible;
            uint32 score;
            uint32 dernierTempsMs;
            uint32 tempsQuestionCouranteMs;
            uint32 masqueManques;
            char texteConsigne[112];
        };

        struct PaquetClic {
            EntetePaquet h;
            uint32 seqClic;
            uint32 numeroQuestion;
            float32 ox, oy, oz;
            float32 dx, dy, dz;
            int32 objetPointeLocal;
        };

        struct PaquetObjet {
            EntetePaquet h;
            int32 indexObjet;
            float32 px, py, pz;
        };
#pragma pack(pop)

    } // namespace

    bool GestionnaireReseauVR::Initialiser(RoleJoueur role,
                                           uint16 portLocal,
                                           const char *hotePair,
                                           uint16 portPair) {
        mRole = role;
        if (net::NkSocket::PlatformInit() == net::NkNetResult::NK_NET_OK) {
            mPlateformeInit = true;
        }

        const net::NkAddress local = net::NkAddress::Any(portLocal);
        if (mSocket.Create(local, net::NkSocket::Type::NK_UDP) != net::NkNetResult::NK_NET_OK) {
            logger.Warnf("[ReseauVR] impossible d'ouvrir le port UDP %u\n", (unsigned)portLocal);
            return false;
        }
        (void)mSocket.SetReuseAddr(true);
        if (mSocket.SetNonBlocking(true) != net::NkNetResult::NK_NET_OK) {
            logger.Warnf("[ReseauVR] passage non-bloquant refuse sur port %u\n", (unsigned)portLocal);
        }

        mAdressePair = net::NkAddress(hotePair, portPair);
        mOuvert = true;
        logger.Infof("[ReseauVR] %s ecoute UDP :%u -> pair %s:%u\n",
                     role == RoleJoueur::GUIDE ? "GUIDE" : "VISITEUR",
                     (unsigned)portLocal, hotePair, (unsigned)portPair);
        return true;
    }

    void GestionnaireReseauVR::ActiverExportCsvLatence(const char *cheminCsv) {
        if (cheminCsv == nullptr || cheminCsv[0] == '\0') {
            return;
        }
        mCheminCsvLatence = cheminCsv;
        NkFile f;
        if (f.Open(mCheminCsvLatence.CStr(), NkFileMode::NK_WRITE | NkFileMode::NK_TRUNCATE)) {
            f.WriteLine("instant_ms;rtt_ms;jitter_ms");
            f.Flush();
        }
    }

    void GestionnaireReseauVR::FinaliserStatsRtt() {
        const usize n = mEchantillonsRttMs.Size();
        if (n > 0) {
            // Copie locale + tri par insertion (zero STL, suffisant pour quelques centaines d'echantillons)
            NkVector<float64> tries = mEchantillonsRttMs;
            for (usize i = 1; i < n; ++i) {
                const float64 cle = tries[i];
                usize j = i;
                while (j > 0 && tries[j - 1] > cle) {
                    tries[j] = tries[j - 1];
                    --j;
                }
                tries[j] = cle;
            }
            if ((n % 2) == 1) {
                mStats.medRttMs = tries[n / 2];
            } else {
                mStats.medRttMs = 0.5 * (tries[n / 2 - 1] + tries[n / 2]);
            }
            if (n > 1) {
                mStats.jitterMoyMs = mSommeJitterMs / (float64)(n - 1);
            }
        }
        if (mStats.pingsEnvoyes > 0) {
            const uint32 recus = (mStats.nbMesuresRtt <= mStats.pingsEnvoyes)
                ? mStats.nbMesuresRtt : mStats.pingsEnvoyes;
            mStats.tauxPertePct = 100.0 * (float64)(mStats.pingsEnvoyes - recus) / (float64)mStats.pingsEnvoyes;
        }
    }

    void GestionnaireReseauVR::Fermer() {
        FinaliserStatsRtt();
        if (mOuvert) {
            mSocket.Close();
            mOuvert = false;
        }
        if (mPlateformeInit) {
            net::NkSocket::PlatformShutdown();
            mPlateformeInit = false;
        }
    }

    void GestionnaireReseauVR::MettreAJour(PieceInfirmerie &piece,
                                           SystemeInteraction &interaction,
                                           const NkVec3f &posTeteMonde,
                                           const NkQuatf &orientTeteMonde) {
        if (!mOuvert) {
            return;
        }

        RecevoirPaquets(piece, interaction);

        const float64 maintenantMs = mHorlogeLocale.Elapsed().ToMilliseconds();
        mDistant.ageDernierPaquetMs = maintenantMs - mInstantDerniereReceptionMs;
        if (mDistant.ageDernierPaquetMs > 2500.0) {
            mDistant.actif = false;
        }

        // 1. Diffusion de la pose de notre tete et de notre rayon a chaque image
        EnvoyerPoseLocale(posTeteMonde, orientTeteMonde, interaction);

        // 2. Mesure periodique de la latence aller-retour (PING toutes les 200 ms)
        if (maintenantMs - mDernierEnvoiPingMs >= 200.0) {
            EnvoyerPing();
            mDernierEnvoiPingMs = maintenantMs;
        }

        // 3. Synchronisation d'un meuble / equipement qu'on vient de reposer
        int32 idxPose = -1;
        NkVec3f posObjet{};
        if (interaction.ObjetVientDEtrePose(idxPose, posObjet)) {
            EnvoyerObjetDeplace(idxPose, posObjet);
        }

        // 4. Flux quiz VR-27 : le Guide diffuse l'etat autoritaire, le Visiteur envoie ses clics
        if (mRole == RoleJoueur::GUIDE) {
            if (maintenantMs - mDernierEnvoiQuizMs >= 150.0) {
                EnvoyerEtatQuiz(interaction.EtatQuiz());
                mDernierEnvoiQuizMs = maintenantMs;
            }
        } else {
            DemandeClicVisiteur nouvClic{};
            if (interaction.ConsommerDemandeClicVisiteur(nouvClic)) {
                mClicAExpedier = nouvClic;
                mReemissionsClicRestantes = 3;
                mProchaineReemissionClicMs = maintenantMs;
            }
            if (mReemissionsClicRestantes > 0 && maintenantMs >= mProchaineReemissionClicMs) {
                if (interaction.EtatQuiz().numeroQuestion == mClicAExpedier.numeroQuestion &&
                    interaction.EtatQuiz().phase == PhaseQuiz::EN_COURS) {
                    EnvoyerClicVisiteur(mClicAExpedier);
                    --mReemissionsClicRestantes;
                    mProchaineReemissionClicMs = maintenantMs + 45.0;
                } else {
                    mReemissionsClicRestantes = 0;
                }
            }
        }
    }

    void GestionnaireReseauVR::RecevoirPaquets(PieceInfirmerie &piece, SystemeInteraction &interaction) {
        uint8 tampon[512];
        for (int32 iter = 0; iter < 32; ++iter) {
            uint32 tailleRecue = 0;
            net::NkAddress source;
            const net::NkNetResult res = mSocket.RecvFrom(tampon, sizeof(tampon), tailleRecue, source);
            if (res != net::NkNetResult::NK_NET_OK || tailleRecue < sizeof(EntetePaquet)) {
                break;
            }

            EntetePaquet ent{};
            std::memcpy(&ent, tampon, sizeof(EntetePaquet));
            if (ent.magique != kMagiqueSygnis) {
                continue;
            }

            ++mStats.paquetsRecus;
            const float64 maintenantMs = mHorlogeLocale.Elapsed().ToMilliseconds();
            mInstantDerniereReceptionMs = maintenantMs;

            if (source.IsValid() && (!mAdressePair.IsValid() || mAdressePair != source)) {
                mAdressePair = source;
            }

            if (ent.type == PKT_POSE_TETE && tailleRecue >= sizeof(PaquetPose)) {
                PaquetPose pkt{};
                std::memcpy(&pkt, tampon, sizeof(PaquetPose));
                if (pkt.h.seq >= mDernierSeqPoseRecu || (mDernierSeqPoseRecu - pkt.h.seq) > 10000u) {
                    mDernierSeqPoseRecu = pkt.h.seq;
                    mDistant.actif = true;
                    mDistant.role = (pkt.h.roleEmetteur == 0) ? RoleJoueur::GUIDE : RoleJoueur::VISITEUR;
                    mDistant.posTete = { pkt.tx, pkt.ty, pkt.tz };
                    mDistant.orientTete = NkQuatf(pkt.qx, pkt.qy, pkt.qz, pkt.qw);
                    mDistant.origRayon = { pkt.rx, pkt.ry, pkt.rz };
                    mDistant.dirRayon = { pkt.dx, pkt.dy, pkt.dz };
                    mDistant.longueurRayon = pkt.longueurRayon;
                    ++mStats.posesRecues;
                }
            } else if (ent.type == PKT_PING && tailleRecue >= sizeof(PaquetPingPong)) {
                PaquetPingPong pong{};
                std::memcpy(&pong, tampon, sizeof(PaquetPingPong));
                pong.h.type = PKT_PONG;
                pong.h.roleEmetteur = (uint8)mRole;
                if (mSocket.SendTo(&pong, sizeof(PaquetPingPong), source) == net::NkNetResult::NK_NET_OK) {
                    ++mStats.paquetsEnvoyes;
                }
            } else if (ent.type == PKT_PONG && tailleRecue >= sizeof(PaquetPingPong)) {
                PaquetPingPong pong{};
                std::memcpy(&pong, tampon, sizeof(PaquetPingPong));
                const float64 rtt = maintenantMs - pong.instantEmetteurMs;
                if (rtt >= 0.0 && rtt < 5000.0) {
                    mStats.dernierRttMs = rtt;
                    if (mStats.nbMesuresRtt == 0 || rtt < mStats.minRttMs) mStats.minRttMs = rtt;
                    if (mStats.nbMesuresRtt == 0 || rtt > mStats.maxRttMs) mStats.maxRttMs = rtt;
                    float64 jitter = 0.0;
                    if (mRttPrecedentMs >= 0.0) {
                        jitter = math::NkFabs(rtt - mRttPrecedentMs);
                        mSommeJitterMs += jitter;
                    }
                    mRttPrecedentMs = rtt;
                    mSommeRttMs += rtt;
                    ++mStats.nbMesuresRtt;
                    mStats.moyRttMs = mSommeRttMs / (float64)mStats.nbMesuresRtt;
                    mEchantillonsRttMs.PushBack(rtt);

                    if (!mCheminCsvLatence.Empty()) {
                        NkFile fc;
                        if (fc.Open(mCheminCsvLatence.CStr(), NkFileMode::NK_WRITE | NkFileMode::NK_APPEND)) {
                            char ligne[96];
                            std::snprintf(ligne, sizeof(ligne), "%.3f;%.3f;%.3f", maintenantMs, rtt, jitter);
                            fc.WriteLine(ligne);
                        }
                    }
                }
            } else if (ent.type == PKT_ETAT_QUIZ && tailleRecue >= sizeof(PaquetQuiz) && mRole == RoleJoueur::VISITEUR) {
                PaquetQuiz pq{};
                std::memcpy(&pq, tampon, sizeof(PaquetQuiz));
                EtatQuizPartage etat{};
                etat.phase = (PhaseQuiz)pq.phase;
                etat.dernierVerdict = pq.dernierVerdict;
                etat.numeroQuestion = pq.numeroQuestion;
                etat.totalQuestions = pq.totalQuestions;
                etat.indexObjetCible = pq.indexObjetCible;
                etat.score = pq.score;
                etat.dernierTempsMs = pq.dernierTempsMs;
                etat.tempsQuestionCouranteMs = pq.tempsQuestionCouranteMs;
                etat.masqueManques = pq.masqueManques;
                std::memcpy(etat.texteConsigne, pq.texteConsigne, sizeof(etat.texteConsigne));
                etat.texteConsigne[sizeof(etat.texteConsigne) - 1] = '\0';
                interaction.AppliquerEtatRecuDuGuide(etat);
            } else if (ent.type == PKT_CLIC_VISITEUR && tailleRecue >= sizeof(PaquetClic) && mRole == RoleJoueur::GUIDE) {
                PaquetClic pc{};
                std::memcpy(&pc, tampon, sizeof(PaquetClic));
                if (pc.seqClic != mDernierSeqClicTraite) {
                    const uint8 v = interaction.ArbitrerGesteVisiteurCoteGuide(
                        piece, pc.numeroQuestion,
                        { pc.ox, pc.oy, pc.oz },
                        { pc.dx, pc.dy, pc.dz });
                    if (v != 0) {
                        mDernierSeqClicTraite = pc.seqClic;
                        EnvoyerEtatQuiz(interaction.EtatQuiz());
                    }
                }
            } else if (ent.type == PKT_OBJET_DEPLACE && tailleRecue >= sizeof(PaquetObjet)) {
                PaquetObjet po{};
                std::memcpy(&po, tampon, sizeof(PaquetObjet));
                piece.DeplacerObjet(po.indexObjet, { po.px, po.py, po.pz });
                piece.PreparerCachesImage();
            }
        }
    }

    void GestionnaireReseauVR::EnvoyerPoseLocale(const NkVec3f &posTeteMonde,
                                                 const NkQuatf &orientTeteMonde,
                                                 const SystemeInteraction &interaction) {
        if (!mAdressePair.IsValid()) return;
        PaquetPose pkt{};
        pkt.h.magique = kMagiqueSygnis;
        pkt.h.type = PKT_POSE_TETE;
        pkt.h.roleEmetteur = (uint8)mRole;
        pkt.h.seq = ++mSeqPoseEnvoi;
        pkt.tx = posTeteMonde.x; pkt.ty = posTeteMonde.y; pkt.tz = posTeteMonde.z;
        pkt.qx = orientTeteMonde.x; pkt.qy = orientTeteMonde.y; pkt.qz = orientTeteMonde.z; pkt.qw = orientTeteMonde.w;
        pkt.rx = interaction.OrigineRayon().x; pkt.ry = interaction.OrigineRayon().y; pkt.rz = interaction.OrigineRayon().z;
        pkt.dx = interaction.DirectionRayon().x; pkt.dy = interaction.DirectionRayon().y; pkt.dz = interaction.DirectionRayon().z;
        pkt.longueurRayon = interaction.LongueurRayon();
        if (mSocket.SendTo(&pkt, sizeof(PaquetPose), mAdressePair) == net::NkNetResult::NK_NET_OK) {
            ++mStats.paquetsEnvoyes;
        }
    }

    void GestionnaireReseauVR::EnvoyerPing() {
        if (!mAdressePair.IsValid()) return;
        PaquetPingPong pkt{};
        pkt.h.magique = kMagiqueSygnis;
        pkt.h.type = PKT_PING;
        pkt.h.roleEmetteur = (uint8)mRole;
        pkt.instantEmetteurMs = mHorlogeLocale.Elapsed().ToMilliseconds();
        if (mSocket.SendTo(&pkt, sizeof(PaquetPingPong), mAdressePair) == net::NkNetResult::NK_NET_OK) {
            ++mStats.paquetsEnvoyes;
            ++mStats.pingsEnvoyes;
        }
    }

    void GestionnaireReseauVR::EnvoyerEtatQuiz(const EtatQuizPartage &quiz) {
        if (!mAdressePair.IsValid()) return;
        PaquetQuiz pq{};
        pq.h.magique = kMagiqueSygnis;
        pq.h.type = PKT_ETAT_QUIZ;
        pq.h.roleEmetteur = (uint8)mRole;
        pq.phase = (uint8)quiz.phase;
        pq.dernierVerdict = quiz.dernierVerdict;
        pq.numeroQuestion = quiz.numeroQuestion;
        pq.totalQuestions = quiz.totalQuestions;
        pq.indexObjetCible = quiz.indexObjetCible;
        pq.score = quiz.score;
        pq.dernierTempsMs = quiz.dernierTempsMs;
        pq.tempsQuestionCouranteMs = quiz.tempsQuestionCouranteMs;
        pq.masqueManques = quiz.masqueManques;
        std::memcpy(pq.texteConsigne, quiz.texteConsigne, sizeof(pq.texteConsigne));
        if (mSocket.SendTo(&pq, sizeof(PaquetQuiz), mAdressePair) == net::NkNetResult::NK_NET_OK) {
            ++mStats.paquetsEnvoyes;
        }
    }

    void GestionnaireReseauVR::EnvoyerClicVisiteur(const DemandeClicVisiteur &clic) {
        if (!mAdressePair.IsValid()) return;
        PaquetClic pc{};
        pc.h.magique = kMagiqueSygnis;
        pc.h.type = PKT_CLIC_VISITEUR;
        pc.h.roleEmetteur = (uint8)mRole;
        pc.seqClic = clic.seqClic;
        pc.numeroQuestion = clic.numeroQuestion;
        pc.ox = clic.origineRayon.x; pc.oy = clic.origineRayon.y; pc.oz = clic.origineRayon.z;
        pc.dx = clic.directionRayon.x; pc.dy = clic.directionRayon.y; pc.dz = clic.directionRayon.z;
        pc.objetPointeLocal = clic.objetPointeLocal;
        if (mSocket.SendTo(&pc, sizeof(PaquetClic), mAdressePair) == net::NkNetResult::NK_NET_OK) {
            ++mStats.paquetsEnvoyes;
        }
    }

    void GestionnaireReseauVR::EnvoyerObjetDeplace(int32 indexObjet, const NkVec3f &posBase) {
        if (!mAdressePair.IsValid()) return;
        PaquetObjet po{};
        po.h.magique = kMagiqueSygnis;
        po.h.type = PKT_OBJET_DEPLACE;
        po.h.roleEmetteur = (uint8)mRole;
        po.indexObjet = indexObjet;
        po.px = posBase.x; po.py = posBase.y; po.pz = posBase.z;
        if (mSocket.SendTo(&po, sizeof(PaquetObjet), mAdressePair) == net::NkNetResult::NK_NET_OK) {
            ++mStats.paquetsEnvoyes;
        }
    }

    void GestionnaireReseauVR::SoumettreDeuxiemeTete3D(NkRender3D *r3d,
                                                       NkMeshSystem *meshes,
                                                       const TroncVueXR &tronc,
                                                       bool modeOptimise,
                                                       StatsRenduPiece &stats) const {
        if (!mDistant.actif || r3d == nullptr || meshes == nullptr) {
            return;
        }

        auto soumettre = [&](NkMeshHandle mesh, const NkVec3f &centre, const NkVec3f &taille,
                             const NkVec3f &teinte, float32 rugosite) {
            const NkAABB boite = {
                { centre.x - taille.x * 0.5f, centre.y - taille.y * 0.5f, centre.z - taille.z * 0.5f },
                { centre.x + taille.x * 0.5f, centre.y + taille.y * 0.5f, centre.z + taille.z * 0.5f }
            };
            if (modeOptimise && !tronc.ContientBoite(boite)) {
                ++stats.elimines;
                return;
            }
            NkDrawCall3D dc;
            dc.mesh = mesh;
            dc.transform = NkMat4f::Translate(centre) * NkMat4f::Scale(taille);
            dc.aabb = boite;
            dc.castShadow = false;
            dc.tint = teinte;
            dc.roughness = rugosite;
            r3d->Submit(dc);
            ++stats.soumis;
        };

        const NkVec3f colAvatar = (mDistant.role == RoleJoueur::GUIDE)
            ? NkVec3f{ 0.20f, 0.78f, 0.42f }  // Guide en vert infirmier
            : NkVec3f{ 0.24f, 0.58f, 0.92f }; // Visiteur en bleu delegue

        // 1. Tete 3D (sphere de 22 cm) + visiere orientee selon le quaternion de la tete distante
        soumettre(meshes->GetSphere(16, 16), mDistant.posTete, { 0.22f, 0.24f, 0.22f }, colAvatar, 0.45f);

        const NkVec3f avantDistant = mDistant.orientTete * NkVec3f{ 0.f, 0.f, -1.f };
        const NkVec3f posVisiere = {
            mDistant.posTete.x + avantDistant.x * 0.10f,
            mDistant.posTete.y + avantDistant.y * 0.10f + 0.02f,
            mDistant.posTete.z + avantDistant.z * 0.10f
        };
        soumettre(meshes->GetCube(), posVisiere, { 0.15f, 0.07f, 0.08f }, { 0.10f, 0.12f, 0.16f }, 0.2f);

        // 2. Buste sous la tete pour bien situer le partenaire dans la piece
        soumettre(meshes->GetCylinder(16),
                  { mDistant.posTete.x, mDistant.posTete.y - 0.34f, mDistant.posTete.z },
                  { 0.32f, 0.42f, 0.20f }, colAvatar, 0.65f);

        // 3. Main et rayon de visee du partenaire
        soumettre(meshes->GetSphere(10, 10), mDistant.origRayon, { 0.07f, 0.07f, 0.07f }, colAvatar, 0.4f);
        const float32 L = math::NkClamp(mDistant.longueurRayon, 0.3f, 3.5f);
        for (int32 s = 1; s <= 6; ++s) {
            const float32 t = ((float32)s / 6.f) * L;
            const NkVec3f pt = {
                mDistant.origRayon.x + mDistant.dirRayon.x * t,
                mDistant.origRayon.y + mDistant.dirRayon.y * t,
                mDistant.origRayon.z + mDistant.dirRayon.z * t
            };
            const float32 r = (s == 6) ? 0.030f : 0.014f;
            soumettre(meshes->GetSphere(8, 8), pt, { r, r, r }, { 0.96f, 0.78f, 0.22f }, 0.25f);
        }
    }

} // namespace sygnis
