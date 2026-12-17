// One Open*Editor function per original CRU dialog (T*Form). Each pushes an editor onto
// the ui::Editor stack with a working copy of its arguments; onOk receives the edited
// copies when the user presses OK, exactly where the original called ShowModal() == mrOk.
#pragma once
#include <functional>
#include "AddCEADataClass.h"
#include "AddDIDDataClass.h"
#include "AudioFormatClass.h"
#include "AudioFormatListClass.h"
#include "ColorFormatListClass.h"
#include "ColorimetryClass.h"
#include "DetailedResolutionClass.h"
#include "DIDDetailedResolutionListClass.h"
#include "ExtensionBlockClass.h"
#include "FreeSyncRangeClass.h"
#include "HDMI2SupportClass.h"
#include "HDMIResolutionClass.h"
#include "HDMISupportClass.h"
#include "HDRStaticMetadataClass.h"
#include "PropertiesClass.h"
#include "SpeakerSetupClass.h"
#include "StandardResolutionClass.h"
#include "TiledDisplayTopologyClass.h"
#include "TVResolutionClass.h"
#include "TVResolutionListClass.h"
#include "VideoCapabilityClass.h"

template <class T> using OnOk = std::function<void(T &)>;

// detailed.cpp     <- DetailedResolutionFormClass
void OpenDetailedResolutionEditor(const DetailedResolutionClass &item, OnOk<DetailedResolutionClass> onOk);
// Highest native refresh rate of the current display (Hz), for the editor's Max refresh button.
void SetDetailedRateHint(double hz);
// Native size of the current display, for the editor's Aspect ratio helper.
void SetDetailedNativeHint(int w, int h);
// Sets a new resolution's refresh rate to that hint (whole Hz).
void ApplyMaxRate(DetailedResolutionClass &item);
// standard.cpp     <- StandardResolutionFormClass
void OpenStandardResolutionEditor(const StandardResolutionClass &item, OnOk<StandardResolutionClass> onOk);
// properties.cpp   <- PropertiesFormClass
void OpenPropertiesEditor(const PropertiesClass &item, OnOk<PropertiesClass> onOk);
// extension.cpp    <- ExtensionBlockFormClass
void OpenExtensionBlockEditor(const ExtensionBlockClass &item, const DetailedResolutionClass &native, const PropertiesClass &properties, OnOk<ExtensionBlockClass> onOk);
// add_cea.cpp      <- AddCEADataFormClass
void OpenAddCEADataEditor(const AddCEADataClass &item, OnOk<AddCEADataClass> onOk);
// add_did.cpp      <- AddDIDDataFormClass
void OpenAddDIDDataEditor(const AddDIDDataClass &item, OnOk<AddDIDDataClass> onOk);
// audio_format.cpp <- AudioFormatFormClass
void OpenAudioFormatEditor(const AudioFormatClass &item, OnOk<AudioFormatClass> onOk);
// audio_list.cpp   <- AudioFormatListFormClass
void OpenAudioFormatListEditor(const AudioFormatListClass &item, OnOk<AudioFormatListClass> onOk);
// colorimetry.cpp  <- ColorimetryFormClass
void OpenColorimetryEditor(const ColorimetryClass &item, OnOk<ColorimetryClass> onOk);
// did_detailed.cpp <- DIDDetailedResolutionListFormClass
void OpenDIDDetailedResolutionListEditor(const DIDDetailedResolutionListClass &item, const DetailedResolutionClass &native, OnOk<DIDDetailedResolutionListClass> onOk);
// freesync.cpp     <- FreeSyncRangeFormClass
void OpenFreeSyncRangeEditor(const FreeSyncRangeClass &item, OnOk<FreeSyncRangeClass> onOk);
// hdmi2.cpp        <- HDMI2SupportFormClass
void OpenHDMI2SupportEditor(const HDMI2SupportClass &item, OnOk<HDMI2SupportClass> onOk);
// hdmi_resolution.cpp <- HDMIResolutionFormClass
void OpenHDMIResolutionEditor(const HDMIResolutionClass &item, OnOk<HDMIResolutionClass> onOk);
// hdmi.cpp         <- HDMISupportFormClass (edits the HDMI block and the extension's color formats)
void OpenHDMISupportEditor(const HDMISupportClass &item, const ColorFormatListClass &colorFormats, std::function<void(HDMISupportClass &, ColorFormatListClass &)> onOk);
// hdr.cpp          <- HDRStaticMetadataFormClass
void OpenHDRStaticMetadataEditor(const HDRStaticMetadataClass &item, OnOk<HDRStaticMetadataClass> onOk);
// speaker.cpp      <- SpeakerSetupFormClass
void OpenSpeakerSetupEditor(const SpeakerSetupClass &item, OnOk<SpeakerSetupClass> onOk);
// tiled.cpp        <- TiledDisplayTopologyFormClass
void OpenTiledDisplayTopologyEditor(const TiledDisplayTopologyClass &item, OnOk<TiledDisplayTopologyClass> onOk);
// tv_resolution.cpp <- TVResolutionFormClass
void OpenTVResolutionEditor(const TVResolutionClass &item, OnOk<TVResolutionClass> onOk);
// tv_list.cpp      <- TVResolutionListFormClass
void OpenTVResolutionListEditor(const TVResolutionListClass &item, OnOk<TVResolutionListClass> onOk);
// video_capability.cpp <- VideoCapabilityFormClass
void OpenVideoCapabilityEditor(const VideoCapabilityClass &item, OnOk<VideoCapabilityClass> onOk);
