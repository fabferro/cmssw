/****************************************************************************
* Authors: 
*  Jan Kašpar (jan.kaspar@gmail.com) 
*  Cristian Baldenegro (crisx.baldenegro@gmail.com)
****************************************************************************/

#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/ESWatcher.h"
#include "FWCore/Utilities/interface/ESGetToken.h"
#include "FWCore/Utilities/interface/InputTag.h"

#include "CalibPPS/AlignmentRelative/interface/StraightTrackAlignment.h"

#include "CondFormats/AlignmentRecord/interface/RPRealAlignmentRecord.h"
#include "Geometry/Records/interface/VeryForwardMisalignedGeometryRecord.h"
#include "Geometry/Records/interface/VeryForwardRealGeometryRecord.h"
#include "Geometry/VeryForwardGeometryBuilder/interface/CTPPSGeometry.h"

#include "DataFormats/CTPPSReco/interface/TotemRPRecHit.h"
#include "DataFormats/CTPPSReco/interface/TotemRPUVPattern.h"
#include "DataFormats/CTPPSReco/interface/CTPPSDiamondRecHit.h"
#include "DataFormats/CTPPSReco/interface/CTPPSPixelRecHit.h"
#include "DataFormats/CTPPSReco/interface/CTPPSPixelLocalTrack.h"

/**
 *\brief An EDAnalyzer that runs StraightTrackAlignment.
 **/
class PPSStraightTrackAligner : public edm::one::EDAnalyzer<> {
public:
  PPSStraightTrackAligner(const edm::ParameterSet &ps);
  ~PPSStraightTrackAligner() override {}

private:
  unsigned int verbosity_;

  edm::InputTag tagUVPatternsStrip_;
  edm::InputTag tagDiamondHits_;
  edm::InputTag tagPixelHits_;
  edm::InputTag tagPixelLocalTracks_;

  edm::EDGetTokenT<std::vector<TotemRPUVPattern>> tokenUVPatternsStrip_;
  edm::EDGetTokenT<std::vector<CTPPSDiamondRecHit>> tokenDiamondHits_;
  edm::EDGetTokenT<std::vector<CTPPSPixelRecHit>> tokenPixelHits_;
  edm::EDGetTokenT<std::vector<CTPPSPixelLocalTrack>> tokenPixelLocalTracks_;

  edm::ESWatcher<VeryForwardRealGeometryRecord> geometryWatcher_;

  edm::ESGetToken<CTPPSGeometry, VeryForwardRealGeometryRecord> esTokenRealGeometry_;
  edm::ESGetToken<CTPPSGeometry, VeryForwardMisalignedGeometryRecord> esTokenMisalignedGeometry_;
  edm::ESGetToken<CTPPSRPAlignmentCorrectionsData, RPRealAlignmentRecord> esTokenRealAlignment_;

  bool worker_initialized_;
  StraightTrackAlignment worker_;

  void analyze(const edm::Event &e, const edm::EventSetup &es) override;

  void endJob() override;
};

using namespace std;
using namespace edm;

//----------------------------------------------------------------------------------------------------

PPSStraightTrackAligner::PPSStraightTrackAligner(const ParameterSet &ps)
    : verbosity_(ps.getUntrackedParameter<unsigned int>("verbosity", 0)),

      tagUVPatternsStrip_(ps.getParameter<edm::InputTag>("tagUVPatternsStrip")),
      tagDiamondHits_(ps.getParameter<edm::InputTag>("tagDiamondHits")),
      tagPixelHits_(ps.getParameter<edm::InputTag>("tagPixelHits")),
      tagPixelLocalTracks_(ps.getParameter<edm::InputTag>("tagPixelLocalTracks")),

      tokenUVPatternsStrip_(consumes<std::vector<TotemRPUVPattern>>(tagUVPatternsStrip_)),
      tokenDiamondHits_(consumes<std::vector<CTPPSDiamondRecHit>>(tagDiamondHits_)),
      tokenPixelHits_(consumes<std::vector<CTPPSPixelRecHit>>(tagPixelHits_)),
      tokenPixelLocalTracks_(consumes<std::vector<CTPPSPixelLocalTrack>>(tagPixelLocalTracks_)),

      esTokenRealGeometry_(esConsumes()),
      esTokenMisalignedGeometry_(esConsumes()),
      esTokenRealAlignment_(esConsumes()),

      worker_initialized_(false),
      worker_(ps) {
  if (!tagPixelHits_.label().empty() && !tagPixelLocalTracks_.label().empty())
    LogWarning("PPS")
        << "Both tagPixelHits and tagPixelLocalTracks are not empty - most likely this not what you want.";
}

//----------------------------------------------------------------------------------------------------

void PPSStraightTrackAligner::analyze(const edm::Event &event, const edm::EventSetup &es) {
  // check if geometry hasn't changed
  if (geometryWatcher_.check(es)) {
    if (worker_initialized_)
      throw cms::Exception("PPS") << "PPSStraightTrackAligner can't cope with changing geometry - change in event "
                                  << event.id() << endl;
  }

  // check if worker already initialised
  if (!worker_initialized_) {
    auto hRealGeometry = es.getHandle(esTokenRealGeometry_);
    auto hMisalignedGeometry = es.getHandle(esTokenMisalignedGeometry_);
    auto hRealAlignment = es.getHandle(esTokenRealAlignment_);

    worker_.begin(hRealAlignment, hRealGeometry, hMisalignedGeometry);
    worker_initialized_ = true;
  }

  // get input
  vector<TotemRPUVPattern> defaultStripUVPatterns;
  const vector<TotemRPUVPattern> *pStripUVPatterns = &defaultStripUVPatterns;
  Handle<vector<TotemRPUVPattern>> inputStripUVPatterns;
  if (!tagUVPatternsStrip_.label().empty()) {
    event.getByToken(tokenUVPatternsStrip_, inputStripUVPatterns);
    pStripUVPatterns = &(*inputStripUVPatterns);
  }

  vector<CTPPSDiamondRecHit> defaultDiamondHits;
  const vector<CTPPSDiamondRecHit> *pDiamondHits = &defaultDiamondHits;
  Handle<vector<CTPPSDiamondRecHit>> inputDiamondHits;
  if (!tagDiamondHits_.label().empty()) {
    event.getByToken(tokenDiamondHits_, inputDiamondHits);
    pDiamondHits = &(*inputDiamondHits);
  }

  vector<CTPPSPixelRecHit> defaultPixelHits;
  const vector<CTPPSPixelRecHit> *pPixelHits = &defaultPixelHits;
  Handle<vector<CTPPSPixelRecHit>> inputPixelHits;
  if (!tagPixelHits_.label().empty()) {
    event.getByToken(tokenPixelHits_, inputPixelHits);
    pPixelHits = &(*inputPixelHits);
  }

  vector<CTPPSPixelLocalTrack> defaultPixelLocalTracks;
  const vector<CTPPSPixelLocalTrack> *pPixelLocalTracks = &defaultPixelLocalTracks;
  Handle<vector<CTPPSPixelLocalTrack>> inputPixelLocalTracks;
  if (!tagPixelLocalTracks_.label().empty()) {
    event.getByToken(tokenPixelLocalTracks_, inputPixelLocalTracks);
    pPixelLocalTracks = &(*inputPixelLocalTracks);
  }

  // feed worker
  worker_.processEvent(event.id(), *pStripUVPatterns, *pDiamondHits, *pPixelHits, *pPixelLocalTracks);
}

//----------------------------------------------------------------------------------------------------

void PPSStraightTrackAligner::endJob() {
  if (worker_initialized_)
    worker_.finish();
  else
    throw cms::Exception("PPS") << "worker not initialized." << endl;
}

DEFINE_FWK_MODULE(PPSStraightTrackAligner);
