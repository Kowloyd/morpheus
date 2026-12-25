// MORPHOS parameter table. The single source of truth for every parameter:
// the DSP reads values by index, the host sees the stable string IDs.
#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

namespace morphos {

enum class Kind { Float, Choice, Bool, Int };

struct ParamDef {
    std::string id, name, group;
    Kind kind;
    float min, max, def;
    float centre;                 // value at the middle of the control; 0 = linear
    std::string unit;
    std::vector<std::string> choices;
    bool memory = false;          // stored in Morph Memory A-D
    bool discrete() const { return kind != Kind::Float; }
    float clamp (float v) const { v = std::min (max, std::max (min, v)); return discrete() ? std::round (v) : v; }
};

// X(enum, id, name, group, kind, min, max, default, centre, unit, choices)
#define MORPHOS_PARAMS(X) \
 X(OscOn,"osc_on","Osc On","OSC",Bool,0,1,1,0,"","") \
 X(OscWave,"osc_wave","Waveform","OSC",Float,0,6,2,0,"wave","") \
 X(OscFreq,"osc_freq","Frequency","OSC",Float,-200,200,0,0,"Hz","") \
 X(OscTune,"osc_tune","Tune","OSC",Float,-12,12,0,0,"st","") \
 X(OscFine,"osc_fine","Fine Tune","OSC",Float,-100,100,0,0,"ct","") \
 X(OscOct,"osc_oct","Octave","OSC",Int,-3,3,0,0,"oct","") \
 X(OscDetune,"osc_detune","Detune","OSC",Float,0,1,0.2f,0,"%","") \
 X(OscPW,"osc_pw","Pulse Width","OSC",Float,0.05f,0.95f,0.35f,0,"%","") \
 X(OscFM,"osc_fm","FM Amount","OSC",Float,0,1,0,0,"%","") \
 X(OscRatio,"osc_ratio","FM Ratio","OSC",Float,0.25f,12,2,2,"x","") \
 X(OscPM,"osc_pm","PM Amount","OSC",Float,0,1,0,0,"%","") \
 X(OscAM,"osc_am","AM Amount","OSC",Float,0,1,0,0,"%","") \
 X(OscShape,"osc_shape","Wave Shape","OSC",Float,0,1,0,0,"%","") \
 X(OscHarm,"osc_harm","Harmonics","OSC",Float,0,1,0,0,"%","") \
 X(OscSub,"osc_sub","Sub Level","OSC",Float,0,1,0.2f,0,"%","") \
 X(OscUni,"osc_uni","Unison Voices","OSC",Int,1,7,3,0,"","") \
 X(OscSpread,"osc_spread","Unison Spread","OSC",Float,0,1,0.6f,0,"%","") \
 X(OscCut,"osc_cut","Tone Cutoff","OSC",Float,40,20000,9000,1000,"Hz","") \
 X(OscRes,"osc_res","Tone Resonance","OSC",Float,0,1,0.1f,0,"%","") \
 X(OscEnv,"osc_env","Tone Env","OSC",Float,-1,1,0.2f,0,"%","") \
 X(OscVol,"osc_vol","Osc Volume","OSC",Float,0,1,0.8f,0,"%","") \
 X(ResOn,"res_on","Resonator On","RES",Bool,0,1,1,0,"","") \
 X(ResMat,"res_mat","Material","RES",Float,0,7,1,0,"mat","") \
 X(ResMode,"res_mode","Operating Mode","RES",Choice,0,2,2,0,"","Tuned|Inharmonic|Hybrid") \
 X(ResReso,"res_reso","Resonance","RES",Float,0,1,0.6f,0,"%","") \
 X(ResInh,"res_inh","Inharmonicity","RES",Float,0,1,0.15f,0,"%","") \
 X(ResDamp,"res_damp","Damping","RES",Float,0,1,0.3f,0,"%","") \
 X(ResExc,"res_exc","Excitation","RES",Float,0,1,0.3f,0,"%","") \
 X(ResPos,"res_pos","Strike Position","RES",Float,0.02f,0.5f,0.23f,0,"%","") \
 X(ResBright,"res_bright","Brightness","RES",Float,0,1,0.55f,0,"%","") \
 X(ResSize,"res_size","Body Size","RES",Float,0,1,0.5f,0,"%","") \
 X(ResDens,"res_dens","Density","RES",Float,0,1,0.7f,0,"%","") \
 X(ResSpread,"res_spread","Mode Spread","RES",Float,0,1,0.5f,0,"%","") \
 X(ResTune,"res_tune","Resonator Tune","RES",Float,-24,24,0,0,"st","") \
 X(ResDecay,"res_decay","Resonator Decay","RES",Float,0.05f,20,3,2,"s","") \
 X(ResVol,"res_vol","Resonator Volume","RES",Float,0,1,0.8f,0,"%","") \
 X(GrnOn,"grn_on","Granular On","GRAIN",Bool,0,1,1,0,"","") \
 X(GrnSrc,"grn_src","Grain Source","GRAIN",Choice,0,4,0,0,"","Internal|Oscillator|Resonator|Noise|All") \
 X(GrnMode,"grn_mode","Grain Mode","GRAIN",Choice,0,3,0,0,"","Cloud|Stream|Scatter|Frozen") \
 X(GrnSize,"grn_size","Grain Size","GRAIN",Float,5,500,90,80,"ms","") \
 X(GrnDens,"grn_dens","Grain Density","GRAIN",Float,1,200,35,30,"/s","") \
 X(GrnPitch,"grn_pitch","Grain Pitch","GRAIN",Float,-24,24,0,0,"st","") \
 X(GrnPos,"grn_pos","Grain Position","GRAIN",Float,0,1,0.2f,0,"%","") \
 X(GrnJit,"grn_jit","Grain Jitter","GRAIN",Float,0,1,0.3f,0,"%","") \
 X(GrnSpread,"grn_spread","Grain Spread","GRAIN",Float,0,1,0.7f,0,"%","") \
 X(GrnRand,"grn_rand","Grain Randomness","GRAIN",Float,0,1,0.1f,0,"%","") \
 X(GrnWin,"grn_win","Grain Window","GRAIN",Float,0,1,0,0,"%","") \
 X(GrnFb,"grn_fb","Grain Feedback","GRAIN",Float,0,0.9f,0.1f,0,"%","") \
 X(GrnDir,"grn_dir","Grain Direction","GRAIN",Float,0,1,0,0,"%","") \
 X(GrnTex,"grn_tex","Grain Texture","GRAIN",Float,0,1,0.3f,0,"%","") \
 X(GrnSeed,"grn_seed","Random Seed","GRAIN",Int,1,999,1,0,"","") \
 X(GrnVol,"grn_vol","Grain Volume","GRAIN",Float,0,1,0.8f,0,"%","") \
 X(NseOn,"nse_on","Noise On","NOISE",Bool,0,1,1,0,"","") \
 X(NseType,"nse_type","Noise Type","NOISE",Choice,0,8,1,0,"","White|Pink|Brown|Band|Digital|Impulse|Stochastic|Friction|Turbulence") \
 X(NseColor,"nse_color","Noise Color","NOISE",Float,-1,1,0,0,"%","") \
 X(NseDens,"nse_dens","Noise Density","NOISE",Float,0,1,0.5f,0,"%","") \
 X(NseCut,"nse_cut","Noise Filter","NOISE",Float,40,18000,3500,1000,"Hz","") \
 X(NseRes,"nse_res","Noise Resonance","NOISE",Float,0,1,0.2f,0,"%","") \
 X(NseMod,"nse_mod","Noise Modulation","NOISE",Float,0,1,0.2f,0,"%","") \
 X(NseRate,"nse_rate","Impulse Rate","NOISE",Float,0.5f,400,20,20,"Hz","") \
 X(NseShape,"nse_shape","Impulse Shape","NOISE",Float,0,1,0.3f,0,"%","") \
 X(NseTurb,"nse_turb","Turbulence","NOISE",Float,0,1,0.2f,0,"%","") \
 X(NseInst,"nse_inst","Instability","NOISE",Float,0,1,0.1f,0,"%","") \
 X(NseVol,"nse_vol","Noise Volume","NOISE",Float,0,1,0.6f,0,"%","") \
 X(AmpA,"amp_a","Attack","AMP",Float,0.001f,10,0.02f,0.5f,"s","") \
 X(AmpD,"amp_d","Decay","AMP",Float,0.005f,10,0.6f,0.7f,"s","") \
 X(AmpS,"amp_s","Sustain","AMP",Float,0,1,0.8f,0,"%","") \
 X(AmpR,"amp_r","Release","AMP",Float,0.005f,15,0.6f,1,"s","") \
 X(AmpVel,"amp_vel","Velocity Sens","AMP",Float,0,1,0.6f,0,"%","") \
 X(MorphX,"morph_x","Morph X","MORPH",Float,0,1,0.3f,0,"%","") \
 X(MorphY,"morph_y","Morph Y","MORPH",Float,0,1,0.3f,0,"%","") \
 X(MorphDepth,"morph_depth","Morph Depth","MORPH",Float,0,1,1,0,"%","") \
 X(MorphSpeed,"morph_speed","Morph Speed","MORPH",Float,0.1f,4,1,1,"x","") \
 X(MorphChar,"morph_char","Morph Character","MORPH",Float,0,1,0.5f,0,"%","") \
 X(MorphCplx,"morph_cplx","Morph Complexity","MORPH",Float,0,1,0.2f,0,"%","") \
 X(MorphSmooth,"morph_smooth","Morph Smoothing","MORPH",Float,0.005f,3,0.05f,0.2f,"s","") \
 X(MorphSrc,"morph_src","Source Morph","MORPH",Float,0,1,1,0,"%","") \
 X(MorphCouple,"morph_couple","Engine Coupling","MORPH",Float,0,1,0.35f,0,"%","") \
 X(Timbre,"tmb_pos","Timbre Morph","TIMBRE",Float,0,1,0,0,"%","") \
 X(TWave,"tmb_wave","Waveform","TIMBRE",Float,-1,1,0.3f,0,"%","") \
 X(THarm,"tmb_harm","Harmonics","TIMBRE",Float,-1,1,0.5f,0,"%","") \
 X(TBright,"tmb_bright","Brightness","TIMBRE",Float,-1,1,0.4f,0,"%","") \
 X(TReso,"tmb_reso","Resonance","TIMBRE",Float,-1,1,0.3f,0,"%","") \
 X(TInh,"tmb_inh","Inharmonicity","TIMBRE",Float,-1,1,0.4f,0,"%","") \
 X(TDens,"tmb_dens","Spectral Density","TIMBRE",Float,-1,1,0.3f,0,"%","") \
 X(TEmph,"tmb_emph","Frequency Emphasis","TIMBRE",Float,-1,1,0,0,"%","") \
 X(TMove,"tmb_move","Spectral Movement","TIMBRE",Float,0,1,0.3f,0,"%","") \
 X(Texture,"tex_pos","Texture Morph","TEXTURE",Float,0,1,0,0,"%","") \
 X(XDens,"tex_dens","Grain Density","TEXTURE",Float,-1,1,0.4f,0,"%","") \
 X(XSize,"tex_size","Grain Size","TEXTURE",Float,-1,1,-0.4f,0,"%","") \
 X(XNoise,"tex_noise","Noise Contribution","TEXTURE",Float,-1,1,0.2f,0,"%","") \
 X(XRand,"tex_rand","Grain Randomness","TEXTURE",Float,-1,1,0.4f,0,"%","") \
 X(XCplx,"tex_cplx","Texture Complexity","TEXTURE",Float,-1,1,0.3f,0,"%","") \
 X(XIrr,"tex_irr","Spectral Irregularity","TEXTURE",Float,0,1,0.3f,0,"%","") \
 X(XMicro,"tex_micro","Micro Modulation","TEXTURE",Float,0,1,0.2f,0,"%","") \
 X(Dynamics,"dyn_pos","Dynamics Morph","DYNAMICS",Float,0,1,0,0,"%","") \
 X(DAtt,"dyn_a","Attack","DYNAMICS",Float,-1,1,0.4f,0,"%","") \
 X(DDec,"dyn_d","Decay","DYNAMICS",Float,-1,1,0,0,"%","") \
 X(DSus,"dyn_s","Sustain","DYNAMICS",Float,-1,1,0,0,"%","") \
 X(DRel,"dyn_r","Release","DYNAMICS",Float,-1,1,0.4f,0,"%","") \
 X(DTrans,"dyn_trans","Transient","DYNAMICS",Float,-1,1,-0.5f,0,"%","") \
 X(DExc,"dyn_exc","Excitation","DYNAMICS",Float,-1,1,0.4f,0,"%","") \
 X(DDamp,"dyn_damp","Damping","DYNAMICS",Float,-1,1,-0.2f,0,"%","") \
 X(DEnergy,"dyn_energy","Energy Distribution","DYNAMICS",Float,-1,1,0,0,"%","") \
 X(M1Dest,"mot1_dest","Destination","MOTION 1",Choice,0,8,3,0,"","Off|Morph X|Morph Y|Morph XY|Depth|Timbre|Texture|Dynamics|Memory") \
 X(M1Mode,"mot1_mode","Motion Mode","MOTION 1",Choice,0,3,0,0,"","Smooth|Fracture|Kinetic|Organic") \
 X(M1Speed,"mot1_speed","Motion Speed","MOTION 1",Float,0.01f,8,0.15f,0.4f,"Hz","") \
 X(M1Depth,"mot1_depth","Motion Depth","MOTION 1",Float,0,1,0,0,"%","") \
 X(M1Sync,"mot1_sync","Tempo Sync","MOTION 1",Bool,0,1,0,0,"","") \
 X(M1Rate,"mot1_rate","Motion Rate","MOTION 1",Choice,0,13,10,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1 Bar|2 Bars|4 Bars|8 Bars") \
 X(M1Phase,"mot1_phase","Motion Phase","MOTION 1",Float,0,1,0,0,"%","") \
 X(M1Shape,"mot1_shape","Motion Shape","MOTION 1",Float,0,1,0.5f,0,"%","") \
 X(M1Dir,"mot1_dir","Motion Direction","MOTION 1",Choice,0,2,0,0,"","Forward|Reverse|Ping-Pong") \
 X(M1Smooth,"mot1_smooth","Motion Smoothing","MOTION 1",Float,0,1,0.3f,0,"%","") \
 X(M1Rand,"mot1_rand","Motion Randomness","MOTION 1",Float,0,1,0,0,"%","") \
 X(M2Dest,"mot2_dest","Destination","MOTION 2",Choice,0,8,5,0,"","Off|Morph X|Morph Y|Morph XY|Depth|Timbre|Texture|Dynamics|Memory") \
 X(M2Mode,"mot2_mode","Motion Mode","MOTION 2",Choice,0,3,3,0,"","Smooth|Fracture|Kinetic|Organic") \
 X(M2Speed,"mot2_speed","Motion Speed","MOTION 2",Float,0.01f,8,0.1f,0.4f,"Hz","") \
 X(M2Depth,"mot2_depth","Motion Depth","MOTION 2",Float,0,1,0,0,"%","") \
 X(M2Sync,"mot2_sync","Tempo Sync","MOTION 2",Bool,0,1,0,0,"","") \
 X(M2Rate,"mot2_rate","Motion Rate","MOTION 2",Choice,0,13,11,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1 Bar|2 Bars|4 Bars|8 Bars") \
 X(M2Phase,"mot2_phase","Motion Phase","MOTION 2",Float,0,1,0,0,"%","") \
 X(M2Shape,"mot2_shape","Motion Shape","MOTION 2",Float,0,1,0.5f,0,"%","") \
 X(M2Dir,"mot2_dir","Motion Direction","MOTION 2",Choice,0,2,0,0,"","Forward|Reverse|Ping-Pong") \
 X(M2Smooth,"mot2_smooth","Motion Smoothing","MOTION 2",Float,0,1,0.3f,0,"%","") \
 X(M2Rand,"mot2_rand","Motion Randomness","MOTION 2",Float,0,1,0,0,"%","") \
 X(MemPos,"mem_pos","Memory Position","MEMORY",Float,0,3,0,0,"mem","") \
 X(MemBlend,"mem_blend","Memory Blend","MEMORY",Float,0,1,0,0,"%","") \
 X(VoiceMode,"voice_mode","Voice Mode","VOICE",Choice,0,2,0,0,"","Poly|Mono|Unison") \
 X(VoiceMax,"voice_max","Polyphony","VOICE",Int,1,16,16,0,"","") \
 X(VoiceUni,"voice_uni","Unison Count","VOICE",Int,2,8,4,0,"","") \
 X(VoiceUniDet,"voice_unidet","Unison Detune","VOICE",Float,0,50,12,0,"ct","") \
 X(Glide,"voice_glide","Glide Time","VOICE",Float,0,3,0,0.3f,"s","") \
 X(Porta,"voice_porta","Portamento","VOICE",Choice,0,1,0,0,"","Always|Legato Only") \
 X(Legato,"voice_legato","Legato","VOICE",Bool,0,1,1,0,"","") \
 X(Priority,"voice_prio","Note Priority","VOICE",Choice,0,2,0,0,"","Last|Low|High") \
 X(BendRange,"bend_range","Bend Range","VOICE",Int,0,48,2,0,"st","") \
 X(MpeOn,"mpe_on","MPE","MPE",Bool,0,1,0,0,"","") \
 X(MpeZone,"mpe_zone","MPE Zone","MPE",Choice,0,1,0,0,"","Lower|Upper") \
 X(MpeChans,"mpe_chans","Member Channels","MPE",Int,1,15,15,0,"","") \
 X(MpeBend,"mpe_bend","MPE Bend Range","MPE",Int,1,96,48,0,"st","") \
 X(L1Wave,"lfo1_wave","Waveform","LFO 1",Choice,0,6,0,0,"","Sine|Triangle|Saw|Reverse Saw|Square|Sample & Hold|Smooth Random") \
 X(L1Rate,"lfo1_rate","Rate","LFO 1",Float,0.01f,30,1,2,"Hz","") \
 X(L1Sync,"lfo1_sync","Tempo Sync","LFO 1",Bool,0,1,0,0,"","") \
 X(L1Div,"lfo1_div","Division","LFO 1",Choice,0,13,8,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1 Bar|2 Bars|4 Bars|8 Bars") \
 X(L1Phase,"lfo1_phase","Phase","LFO 1",Float,0,1,0,0,"%","") \
 X(L1Depth,"lfo1_depth","Depth","LFO 1",Float,0,1,1,0,"%","") \
 X(L2Wave,"lfo2_wave","Waveform","LFO 2",Choice,0,6,1,0,"","Sine|Triangle|Saw|Reverse Saw|Square|Sample & Hold|Smooth Random") \
 X(L2Rate,"lfo2_rate","Rate","LFO 2",Float,0.01f,30,0.3f,2,"Hz","") \
 X(L2Sync,"lfo2_sync","Tempo Sync","LFO 2",Bool,0,1,0,0,"","") \
 X(L2Div,"lfo2_div","Division","LFO 2",Choice,0,13,10,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1 Bar|2 Bars|4 Bars|8 Bars") \
 X(L2Phase,"lfo2_phase","Phase","LFO 2",Float,0,1,0,0,"%","") \
 X(L2Depth,"lfo2_depth","Depth","LFO 2",Float,0,1,1,0,"%","") \
 X(E1A,"env1_a","Attack","ENV 1",Float,0.001f,10,0.01f,0.5f,"s","") \
 X(E1D,"env1_d","Decay","ENV 1",Float,0.005f,10,0.5f,0.7f,"s","") \
 X(E1S,"env1_s","Sustain","ENV 1",Float,0,1,0,0,"%","") \
 X(E1R,"env1_r","Release","ENV 1",Float,0.005f,15,0.5f,1,"s","") \
 X(E2A,"env2_a","Attack","ENV 2",Float,0.001f,10,1,0.5f,"s","") \
 X(E2D,"env2_d","Decay","ENV 2",Float,0.005f,10,1,0.7f,"s","") \
 X(E2S,"env2_s","Sustain","ENV 2",Float,0,1,1,0,"%","") \
 X(E2R,"env2_r","Release","ENV 2",Float,0.005f,15,1,1,"s","") \
 X(RndRate,"rnd_rate","Random Rate","RANDOM",Float,0.05f,20,1,1.5f,"Hz","") \
 X(RndSmooth,"rnd_smooth","Random Smooth","RANDOM",Float,0,1,0.8f,0,"%","") \
 X(SHRate,"sh_rate","S&H Rate","RANDOM",Float,0.05f,40,4,3,"Hz","") \
 X(SHSync,"sh_sync","S&H Sync","RANDOM",Bool,0,1,0,0,"","") \
 X(SHDiv,"sh_div","S&H Division","RANDOM",Choice,0,13,4,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1 Bar|2 Bars|4 Bars|8 Bars") \
 X(ArpOn,"arp_on","Arp On","ARP",Bool,0,1,0,0,"","") \
 X(ArpMode,"arp_mode","Arp Mode","ARP",Choice,0,5,0,0,"","Up|Down|Up/Down|Random|Chord|As Played") \
 X(ArpSync,"arp_sync","Tempo Sync","ARP",Bool,0,1,1,0,"","") \
 X(ArpDiv,"arp_div","Division","ARP",Choice,0,13,4,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1 Bar|2 Bars|4 Bars|8 Bars") \
 X(ArpRate,"arp_rate","Free Rate","ARP",Float,0.5f,30,8,6,"Hz","") \
 X(ArpOct,"arp_oct","Octave Range","ARP",Int,1,4,1,0,"","") \
 X(ArpGate,"arp_gate","Gate","ARP",Float,0.05f,1,0.6f,0,"%","") \
 X(ArpSwing,"arp_swing","Swing","ARP",Float,0,1,0,0,"%","") \
 X(ArpVel,"arp_vel","Velocity","ARP",Float,0,1,0,0,"%","") \
 X(ArpHold,"arp_hold","Hold","ARP",Bool,0,1,0,0,"","") \
 X(ArpRetrig,"arp_retrig","Retrigger","ARP",Bool,0,1,1,0,"","") \
 X(SeqOn,"seq_on","Note Sequencer","SEQ",Bool,0,1,0,0,"","") \
 X(SeqMorph,"seq_morph","Morph Sequencer","SEQ",Bool,0,1,0,0,"","") \
 X(SeqFree,"seq_free","Free Run","SEQ",Bool,0,1,0,0,"","") \
 X(SeqRate,"seq_rate","Step Rate","SEQ",Choice,0,13,4,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1 Bar|2 Bars|4 Bars|8 Bars") \
 X(SeqSwing,"seq_swing","Swing","SEQ",Float,0,1,0,0,"%","") \
 X(SeqDir,"seq_dir","Direction","SEQ",Choice,0,3,0,0,"","Forward|Reverse|Ping-Pong|Random") \
 X(SeqLen,"seq_len","Pattern Length","SEQ",Int,1,16,16,0,"","") \
 X(SeqReset,"seq_reset","Step Reset","SEQ",Bool,0,1,1,0,"","") \
 X(SeqRand,"seq_rand","Randomization","SEQ",Float,0,1,0,0,"%","") \
 X(Bpm,"int_bpm","Internal Tempo","SEQ",Float,30,300,120,0,"bpm","") \
 X(FltOn,"flt_on","Filter On","FILTER",Bool,0,1,0,0,"","") \
 X(FltMode,"flt_mode","Filter Mode","FILTER",Choice,0,4,0,0,"","Low-pass|High-pass|Band-pass|Notch|Morphing") \
 X(FltCut,"flt_cut","Cutoff","FILTER",Float,20,20000,8000,1000,"Hz","") \
 X(FltRes,"flt_res","Resonance","FILTER",Float,0,1,0.2f,0,"%","") \
 X(FltDrive,"flt_drive","Drive","FILTER",Float,0,1,0,0,"%","") \
 X(FltMorph,"flt_morph","Filter Morph","FILTER",Float,0,1,0,0,"%","") \
 X(FltMix,"flt_mix","Mix","FILTER",Float,0,1,1,0,"%","") \
 X(SatOn,"sat_on","Saturation On","SATURATION",Bool,0,1,0,0,"","") \
 X(SatMode,"sat_mode","Saturation Mode","SATURATION",Choice,0,3,0,0,"","Soft|Tube|Hard|Experimental") \
 X(SatDrive,"sat_drive","Drive","SATURATION",Float,0,1,0.3f,0,"%","") \
 X(SatMix,"sat_mix","Mix","SATURATION",Float,0,1,0.7f,0,"%","") \
 X(ChoOn,"cho_on","Chorus On","DIMENSION",Bool,0,1,0,0,"","") \
 X(ChoRate,"cho_rate","Rate","DIMENSION",Float,0.02f,8,0.5f,0.8f,"Hz","") \
 X(ChoDepth,"cho_depth","Depth","DIMENSION",Float,0,1,0.4f,0,"%","") \
 X(ChoWidth,"cho_width","Width","DIMENSION",Float,0,1,0.8f,0,"%","") \
 X(ChoFb,"cho_fb","Feedback","DIMENSION",Float,0,0.9f,0.1f,0,"%","") \
 X(ChoMix,"cho_mix","Mix","DIMENSION",Float,0,1,0.4f,0,"%","") \
 X(DlyOn,"dly_on","Delay On","SPECTRAL DELAY",Bool,0,1,0,0,"","") \
 X(DlySync,"dly_sync","Tempo Sync","SPECTRAL DELAY",Bool,0,1,1,0,"","") \
 X(DlyDiv,"dly_div","Division","SPECTRAL DELAY",Choice,0,9,6,0,"","1/64|1/32T|1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2") \
 X(DlyTime,"dly_time","Time","SPECTRAL DELAY",Float,5,2000,350,350,"ms","") \
 X(DlyFb,"dly_fb","Feedback","SPECTRAL DELAY",Float,0,0.95f,0.4f,0,"%","") \
 X(DlyShift,"dly_shift","Spectral Shift","SPECTRAL DELAY",Float,-1,1,0.2f,0,"%","") \
 X(DlyFilter,"dly_filter","Filter","SPECTRAL DELAY",Float,300,18000,6000,3000,"Hz","") \
 X(DlyDiff,"dly_diff","Diffusion","SPECTRAL DELAY",Float,0,1,0.3f,0,"%","") \
 X(DlyMix,"dly_mix","Mix","SPECTRAL DELAY",Float,0,1,0.3f,0,"%","") \
 X(ShmOn,"shm_on","Shimmer On","SHIMMER",Bool,0,1,0,0,"","") \
 X(ShmPitch,"shm_pitch","Pitch","SHIMMER",Float,-12,24,12,0,"st","") \
 X(ShmFb,"shm_fb","Feedback","SHIMMER",Float,0,0.95f,0.5f,0,"%","") \
 X(ShmDiff,"shm_diff","Diffusion","SHIMMER",Float,0,1,0.7f,0,"%","") \
 X(ShmDecay,"shm_decay","Decay","SHIMMER",Float,0.2f,20,4,3,"s","") \
 X(ShmMix,"shm_mix","Mix","SHIMMER",Float,0,1,0.3f,0,"%","") \
 X(RevOn,"rev_on","Reverb On","MORPH REVERB",Bool,0,1,1,0,"","") \
 X(RevSize,"rev_size","Size","MORPH REVERB",Float,0,1,0.6f,0,"%","") \
 X(RevDecay,"rev_decay","Decay","MORPH REVERB",Float,0.2f,30,3,3,"s","") \
 X(RevPre,"rev_pre","Pre-delay","MORPH REVERB",Float,0,250,15,0,"ms","") \
 X(RevDamp,"rev_damp","Damping","MORPH REVERB",Float,0,1,0.4f,0,"%","") \
 X(RevDiff,"rev_diff","Diffusion","MORPH REVERB",Float,0,1,0.7f,0,"%","") \
 X(RevWidth,"rev_width","Width","MORPH REVERB",Float,0,1,1,0,"%","") \
 X(RevMix,"rev_mix","Mix","MORPH REVERB",Float,0,1,0.22f,0,"%","") \
 X(PatchGain,"patch_gain","Patch Gain","MASTER",Float,-24,24,0,0,"dB","") \
 X(MasterVol,"master_vol","Master Volume","MASTER",Float,-60,6,-6,-12,"dB","") \
 X(MasterWidth,"master_width","Master Width","MASTER",Float,0,2,1,0,"%","") \
 X(ClipOn,"master_clip","Clip Protection","MASTER",Bool,0,1,1,0,"","") \
 X(Quality,"quality","Quality","MASTER",Choice,0,2,1,0,"","Eco|Standard|High")

enum P : int {
#define X(e,...) e,
    MORPHOS_PARAMS(X)
#undef X
    ChanFirst,                              // 4 engines x {pan,mute,solo,send}
    MtxFirst = ChanFirst + 4 * 4,           // 12 slots x {src,dst,amt,pol,curve}
    SeqFirst = MtxFirst + 12 * 5,           // 16 steps x 9
    NumParams = SeqFirst + 16 * 9
};
enum ChanField { ChPan, ChMute, ChSolo, ChSend };
enum MtxField  { MxSrc, MxDst, MxAmt, MxPol, MxCurve };
enum StepField { StOn, StNote, StVel, StGate, StProb, StRatchet, StX, StY, StDepth };
constexpr int chanParam (int ch, int f)   { return ChanFirst + ch * 4 + f; }
constexpr int mtxParam  (int slot, int f) { return MtxFirst + slot * 5 + f; }
constexpr int stepParam (int step, int f) { return SeqFirst + step * 9 + f; }

enum ModSrc { MsNone, MsLfo1, MsLfo2, MsEnv1, MsEnv2, MsRandom, MsSH, MsVel, MsWheel, MsPress, MsTimbre, MsKey, MsExpr, MsMot1, MsMot2, NumModSrc };
enum ModDst { MdNone, MdPitch, MdWave, MdShape, MdFM, MdOscCut, MdResFreq, MdResDamp, MdResMat, MdGrnSize, MdGrnDens, MdGrnPitch, MdGrnPos,
              MdNseColor, MdNseCut, MdX, MdY, MdDepth, MdCplx, MdTimbre, MdTexture, MdDynamics, MdAmp, NumVoiceDst,
              MdMemory = NumVoiceDst, MdFltCut, MdFltRes, MdSatDrive, MdChoDepth, MdDlyFb, MdDlyMix, MdShmMix, MdRevMix, NumModDst };

const std::vector<ParamDef>& paramDefs();
int  paramIndex (const std::string& id);     // -1 when unknown
std::string paramText (int index, float value);
constexpr double kDivBeats[14] = { 1.0/16, 1.0/12, 1.0/8, 1.0/6, 1.0/4, 1.0/3, 1.0/2, 2.0/3, 1, 2, 4, 8, 16, 32 };
inline const char* const kWaveNames[7] = { "Sine","Triangle","Saw","Square","Pulse","Wavetable","Procedural" };
inline const char* const kMaterialNames[8] = { "Metal","Glass","Wood","Ceramic","String","Hollow","Synthetic","Experimental" };
} // namespace morphos
