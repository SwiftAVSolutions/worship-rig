#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
using namespace juce;
namespace {
const char* keys[] = {"comp","drive","level","bass","mid","treble","chorus","trem","d1","d2","fb","verb","size","shim"};
struct Preset { const char* name; float bpm; float v[14]; };
// Starting points inspired by each style, not the teams' actual patches
const Preset presets[] = {
 {"Hillsong-style ambient",72,{.5f,.15f,1,0,-2,2,.3f,0,.45f,.25f,.45f,.5f,.75f,.15f}},
 {"Hillsong-style lead",72,{.6f,.55f,.8f,0,2,2,.15f,0,.4f,.25f,.4f,.3f,.6f,0}},
 {"Bethel-style swells",68,{.6f,.1f,1,-2,-2,1,.35f,0,.35f,.4f,.6f,.7f,.95f,.35f}},
 {"Bethel-style edge",70,{.4f,.35f,.95f,1,1,3,0,.25f,.35f,.2f,.4f,.4f,.7f,.08f}},
 {"Elevation-style anthem",76,{.45f,.65f,.75f,1,2,2,0,0,.3f,.15f,.35f,.25f,.5f,0}},
 {"Maverick City-style warm",66,{.55f,.12f,1,2,0,-1,.4f,.15f,0,.2f,.25f,.3f,.55f,0}},
 {"Passion-style drive",128,{.4f,.45f,.85f,-1,1,3,0,0,.45f,.1f,.35f,.2f,.4f,0}},
 {"Dry clean",72,{.3f,0,1,0,0,0,0,0,0,0,0,.1f,.3f,0}}};

struct Amp { const char* name; float hp, gain, bias; int stages; float bass, midHz, mid, treble, pres, cabLo, cabHi, out; };
const Amp amps[] = {
 {"American Clean",70,1.3f,0,1,2,500,-5,3,1,80,6000,.8f},
 {"Glassy Clean",100,1.1f,0,1,0,600,-6,5,3,90,7000,.85f},
 {"Jazz Clean",50,1,0,1,3,800,-1,0,-2,70,4500,.85f},
 {"Tweed Warm",60,2.5f,.2f,1,3,700,2,-2,0,80,4500,.65f},
 {"Tweed Breakup",80,5,.3f,1,2,900,3,0,1,90,4800,.55f},
 {"Small Combo",150,4,.25f,1,-2,1000,4,0,0,130,4200,.6f},
 {"British Chime",110,3,.15f,1,-2,1500,2,4,4,90,6500,.6f},
 {"Chime Top Boost",140,6,.2f,1,-3,1800,3,5,4,90,6500,.5f},
 {"Boutique Chime",100,4,.1f,1,0,1200,2,3,3,85,6200,.55f},
 {"Boutique Overdrive",120,5,.1f,2,1,800,5,-1,1,90,5000,.45f},
 {"British Plexi",110,8,.15f,1,-1,800,4,2,3,85,5500,.45f},
 {"British Lead 800",150,7,.1f,2,0,900,4,2,3,85,5300,.4f},
 {"Class A Crunch",100,7,.35f,1,0,1100,3,2,2,90,5800,.45f},
 {"Singing Lead",140,9,.1f,2,1,1000,6,-2,0,90,4800,.38f},
 {"Modern High Gain",160,14,0,2,3,700,-5,3,4,80,5200,.35f},
 {"Rectified Heavy",130,18,0,2,4,600,-7,3,3,75,5000,.33f}};
const int numAmps=16;
const int presetAmp[]={7,12,9,9,11,4,11,1}; // 0 = no amp
StringArray ampNames() { StringArray a{"Off"}; for (auto& m : amps) a.add(m.name); return a; }

AudioProcessorValueTreeState::ParameterLayout layout() {
  AudioProcessorValueTreeState::ParameterLayout l;
  auto f = [&](const char* id, const char* name, float lo, float hi, float def) {
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1}, name, NormalisableRange<float>(lo,hi), def)); };
  auto b = [&](const char* id, const char* name, bool def) {
    l.add(std::make_unique<AudioParameterBool>(ParameterID{id,1}, name, def)); };
  l.add(std::make_unique<AudioParameterChoice>(ParameterID{"amp",1},"Amp",ampNames(),1));
  b("mute","Mute",false); b("input2","Use input 2",false);
  f("gain","Input gain",0,3,1); f("gate","Gate threshold (dB)",-90,-30,-60);
  f("comp","Compressor",0,1,.5f); f("drive","Drive",0,1,.15f); f("level","Drive level",0,1.5f,1);
  f("bass","Bass (dB)",-12,12,0); f("mid","Middle (dB)",-12,12,-2); f("treble","Treble (dB)",-12,12,2);
  b("cab","Cab sim",true);
  f("chorus","Chorus",0,1,.3f); f("trem","Tremolo",0,.9f,0);
  f("bpm","Tempo (BPM)",40,200,72); f("d1","Dotted eighth delay",0,.8f,.45f); f("d2","Quarter delay",0,.8f,.25f);
  f("fb","Delay repeats",0,.75f,.45f);
  f("verb","Reverb mix",0,1.2f,.5f); f("size","Reverb size",0,1,.75f); f("shim","Shimmer",0,.7f,.15f);
  f("master","Master volume",0,1,.5f);
  return l;
}
}

class Rig : public AudioProcessor {
public:
  Rig() : AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo())
                                          .withOutput("Out",AudioChannelSet::stereo())),
          state(*this,nullptr,"rig",layout()) {}
  AudioProcessorValueTreeState state;
  float p(const char* id) const { return state.getRawParameterValue(id)->load(); }
  void set(const char* id, float v) {
    auto* q = state.getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); }
  void load(int i) {
    for (int k=0;k<14;++k) set(keys[k], presets[i].v[k]);
    set("bpm", presets[i].bpm); set("amp",(float)presetAmp[i]); set("cab",1);
  }
  void prepareToPlay(double rate, int maxBlock) override {
    sr = rate; block = jmax(64,maxBlock); for (auto& q : slot) ready(q);
    dsp::ProcessSpec s{rate,1,1};
    gate.prepare(s); comp.prepare(s); chorus.prepare(s);
    gate.setRatio(4); gate.setAttack(1); gate.setRelease(120);
    comp.setRatio(4); comp.setAttack(8); comp.setRelease(180);
    chorus.setRate(.8f); chorus.setDepth(.25f); chorus.setCentreDelay(12); chorus.setFeedback(0);
    for (auto* d : {&d1,&d2}) { d->setMaximumDelayInSamples((int)(rate*2)); d->prepare(s); }
    window = (float)(rate*.08); shifter.setMaximumDelayInSamples((int)window+4); shifter.prepare(s);
    reverb.setSampleRate(rate); reverb.reset();
    update(); for (auto& x : filt) x.reset(); for (auto& x : ampF) x.reset();
    phase = lfo = 0; time = (float)(60.0/p("bpm")*rate);
  }
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout& l) const override {
    return l.getMainOutputChannelSet()==AudioChannelSet::stereo()
        && !l.getMainInputChannelSet().isDisabled(); }
  void core(AudioBuffer<float>& buf) {
    ScopedNoDenormals nd;
    update();
    const int in = (p("input2")>.5f && getTotalNumInputChannels()>1) ? 1 : 0;
    auto* L = buf.getWritePointer(0); auto* R = buf.getWritePointer(1);
    const float gain=p("gain"), c=p("comp"), drive=p("drive"), level=p("level")*(1-drive*.5f),
      trem=p("trem"), a1=p("d1"), a2=p("d2"), fb=p("fb"), verb=p("verb"), shim=p("shim"),
      vol=p("mute")>.5f ? 0 : p("master"), k=1+drive*40;
    const bool cab = p("cab")>.5f;
    const int model = roundToInt(p("amp"));
    const float target=(float)(60.0/p("bpm")*sr);
    for (int i=0;i<buf.getNumSamples();++i) {
      float x = buf.getSample(in,i)*gain;
      x = gate.processSample(0,x);
      x = comp.processSample(0,x)*(1+c);
      if (drive>.01f) x = std::tanh(k*x)/std::tanh(k);
      x *= level;
      if (model>0) {
        const Amp& m=amps[model-1];
        x = ampF[1].processSample(ampF[0].processSample(x));
        for (int n=0;n<m.stages;++n)
          x = std::tanh(x*(n==0?m.gain:2.f)+m.bias)-std::tanh(m.bias);
        for (int n=2;n<6;++n) x = ampF[n].processSample(x);
        x *= m.out;
      }
      for (int n=0;n<3;++n) x = filt[n].processSample(x);
      if (cab) for (int n=3;n<6;++n) x = filt[n].processSample(x);
      x = chorus.processSample(0,x);
      x *= 1-trem*(.5f+.5f*std::sin(lfo));
      lfo += (float)(MathConstants<double>::twoPi*5/sr);
      if (lfo>MathConstants<float>::twoPi) lfo -= MathConstants<float>::twoPi;

      time += (target-time)*.0005f;
      const float e1=d1.popSample(0,time*.75f), e2=d2.popSample(0,time);
      d1.pushSample(0,x+e1*fb); d2.pushSample(0,x+e2*fb);
      const float bus = x+e1*a1+e2*a2;

      // octave-up shimmer: two crossfaded ramping delays
      shifter.pushSample(0,bus);
      const float ph2 = std::fmod(phase+.5f,1.f);
      float up = shifter.popSample(0,window*(1-phase),false)*std::sin(MathConstants<float>::pi*phase);
      up += shifter.popSample(0,window*(1-ph2))*std::sin(MathConstants<float>::pi*ph2);
      phase += 1/window; if (phase>=1) phase -= 1;

      float wl = bus+up*shim*2, wr = wl;
      reverb.processStereo(&wl,&wr,1);
      auto out = [vol](float v) { v*=vol; return std::abs(v)<.8f ? v
        : std::copysign(.8f+.19f*std::tanh((std::abs(v)-.8f)/.19f), v); };
      L[i] = out(bus+wl*verb); R[i] = out(bus+wr*verb);
    }
  }
  AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const String getName() const override { return "Worship Rig"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 8; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const String getProgramName(int) override { return {}; }
  void changeProgramName(int,const String&) override {}
  struct Slot { std::unique_ptr<AudioPluginInstance> fx; PluginDescription desc; bool on=false; AudioBuffer<float> tmp; };
  Slot slot[2];
  std::atomic<int> midiEvent{-1};
  std::function<void()> closeWindows;
  void run(Slot& s, AudioBuffer<float>& buf, MidiBuffer& m) {
    const int n=buf.getNumSamples();
    if (!s.on || !s.fx || n>s.tmp.getNumSamples()) return;
    AudioBuffer<float> t(s.tmp.getArrayOfWritePointers(), s.tmp.getNumChannels(), n);
    t.clear(); for (int c=0;c<2;++c) t.copyFrom(c,0,buf,c,0,n);
    s.fx->processBlock(t,m);
    for (int c=0;c<2;++c) buf.copyFrom(c,0,t,jmin(c,jmax(0,s.fx->getTotalNumOutputChannels()-1)),0,n);
  }
  void processBlock(AudioBuffer<float>& buf, MidiBuffer& midi) override {
    for (const auto meta : midi) { auto m=meta.getMessage();
      if (m.isProgramChange()) midiEvent=1000+m.getProgramChangeNumber();
      else if (m.isController() && m.getControllerValue()>=64) midiEvent=m.getControllerNumber(); }
    MidiBuffer none;
    const ScopedTryLock l(lock);
    const int in = (p("input2")>.5f && getTotalNumInputChannels()>1) ? 1 : 0;
    buf.copyFrom(1-in,0,buf,in,0,buf.getNumSamples());
    if (l.isLocked()) run(slot[0],buf,none);
    core(buf);
    if (l.isLocked()) run(slot[1],buf,none);
    if (p("mute")>.5f) buf.clear();
  }
  void ready(Slot& s) {
    if (!s.fx) return;
    s.fx->setPlayConfigDetails(2,2,sr,block); s.fx->prepareToPlay(sr,block);
    s.tmp.setSize(jmax(2,s.fx->getTotalNumInputChannels(),s.fx->getTotalNumOutputChannels()),block);
  }
  bool loadPlugin(int i, const PluginDescription& d) {
    if (closeWindows) closeWindows();
    VST3PluginFormat format; String err;
    Slot n; n.fx=format.createInstanceFromDescription(d,sr,block,err);
    if (!n.fx) return false;
    n.desc=d; n.on=true; ready(n);
    const ScopedLock l(lock); std::swap(slot[i],n); return true;
  }
  std::unique_ptr<XmlElement> snapshot() {
    auto x=state.copyState().createXml();
    for (int i=0;i<2;++i) if (slot[i].on && slot[i].fx) {
      auto* e=x->createNewChildElement("PLUG"); e->setAttribute("slot",i);
      MemoryBlock m; slot[i].fx->getStateInformation(m); e->setAttribute("data",m.toBase64Encoding());
      e->addChildElement(slot[i].desc.createXml().release()); }
    return x;
  }
  void restore(const XmlElement& src, bool keepLevels) {
    XmlElement x(src);
    const float mu=p("mute"), in=p("input2"), vol=p("master");
    slot[0].on=slot[1].on=false;
    for (auto* e : x.getChildWithTagNameIterator("PLUG")) {
      const int i=jlimit(0,1,e->getIntAttribute("slot"));
      PluginDescription d;
      if (!e->getFirstChildElement() || !d.loadFromXml(*e->getFirstChildElement())) continue;
      if (!slot[i].fx || !slot[i].desc.isDuplicateOf(d)) { if (!loadPlugin(i,d)) continue; }
      MemoryBlock m; m.fromBase64Encoding(e->getStringAttribute("data"));
      slot[i].fx->setStateInformation(m.getData(),(int)m.getSize()); slot[i].on=true;
    }
    x.deleteAllChildElementsWithTagName("PLUG");
    state.replaceState(ValueTree::fromXml(x));
    if (keepLevels) { set("mute",mu); set("input2",in); set("master",vol); }
  }
  void getStateInformation(MemoryBlock& m) override { copyXmlToBinary(*snapshot(),m); }
  void setStateInformation(const void* d,int n) override {
    if (auto x=getXmlFromBinary(d,n)) restore(*x,false); }
  CriticalSection lock; int block=512;
private:
  void update() {
    using C = dsp::IIR::ArrayCoefficients<float>;
    auto db = [this](const char* id) { return Decibels::decibelsToGain(p(id)); };
    gate.setThreshold(p("gate")); comp.setThreshold(-10-25*p("comp"));
    chorus.setMix(p("chorus")*.5f);
    *filt[0].coefficients = C::makeLowShelf(sr,150,.7f,db("bass"));
    *filt[1].coefficients = C::makePeakFilter(sr,750,.8f,db("mid"));
    *filt[2].coefficients = C::makeHighShelf(sr,3200,.7f,db("treble"));
    const int sel=roundToInt(p("amp"));
    const Amp& m=amps[jmax(1,sel)-1];
    auto g = [](float d) { return Decibels::decibelsToGain(d); };
    *ampF[0].coefficients = C::makeHighPass(sr,m.hp);
    *ampF[1].coefficients = C::makeLowPass(sr,9000);
    *ampF[2].coefficients = C::makeLowShelf(sr,160,.7f,g(m.bass));
    *ampF[3].coefficients = C::makePeakFilter(sr,m.midHz,.8f,g(m.mid));
    *ampF[4].coefficients = C::makeHighShelf(sr,2800,.7f,g(m.treble));
    *ampF[5].coefficients = C::makePeakFilter(sr,4000,1,g(m.pres));
    *filt[3].coefficients = C::makeHighPass(sr,sel>0?m.cabLo:85);
    *filt[4].coefficients = C::makePeakFilter(sr,2500,1,1.4f);
    *filt[5].coefficients = C::makeLowPass(sr,sel>0?m.cabHi:5200);
    reverb.setParameters({p("size"),.4f,.35f,0,1,0});
  }
  double sr = 48000;
  float phase=0, lfo=0, window=3840, time=40000;
  dsp::NoiseGate<float> gate; dsp::Compressor<float> comp; dsp::Chorus<float> chorus;
  dsp::IIR::Filter<float> filt[6], ampF[6];
  dsp::DelayLine<float> d1, d2, shifter;
  Reverb reverb;
};

static File dataDir() {
  auto f=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("WorshipRig");
  f.createDirectory(); return f;
}
struct PluginWindow : DocumentWindow {
  PluginWindow(AudioProcessorEditor* e) : DocumentWindow(e->getAudioProcessor()->getName(),Colours::black,closeButton) {
    setUsingNativeTitleBar(true); setContentOwned(e,true); centreWithSize(getWidth(),getHeight()); setVisible(true); }
  void closeButtonPressed() override { setVisible(false); }
};

class Editor : public AudioProcessorEditor, private Timer {
public:
  Editor(Rig& r) : AudioProcessorEditor(r), rig(r), knobs(r) {
    live.addLines(dataDir().getChildFile("live.txt").loadFileAsString()); live.removeEmptyStrings();
    auto map=StringArray::fromTokens(dataDir().getChildFile("midi.txt").loadFileAsString()," ","");
    for (int i=0;i<4;++i) cc[i]= i<map.size() ? map[i].getIntValue() : 80+i;
    auto q=StringArray::fromTokens(dataDir().getChildFile("amps.txt").loadFileAsString()," ","");
    const int defaults[]={1,7,11,14};
    for (int i=0;i<4;++i) { quick[i]=jlimit(1,numAmps,i<q.size()?q[i].getIntValue():defaults[i]);
      addAndMakeVisible(ampBtn[i]); ampBtn[i].setWantsKeyboardFocus(false);
      ampBtn[i].setColour(TextButton::buttonOnColourId,Colour(0xffb9791f));
      ampBtn[i].onClick=[this,i]{ act(4+i); };
      assign.addItem("Put current amp on button "+String(i+1),i+1); }
    addAndMakeVisible(assign); assign.setTextWhenNothingSelected("Set up live amp buttons");
    assign.onChange=[this]{ const int i=assign.getSelectedId()-1, m=roundToInt(rig.p("amp"));
      if (i>=0 && m>0) { quick[i]=m; nameButtons();
        dataDir().getChildFile("amps.txt").replaceWithText(String(quick[0])+" "+String(quick[1])+" "+String(quick[2])+" "+String(quick[3])); }
      assign.setSelectedId(0,dontSendNotification); };
    nameButtons();
    name.setTextToShowWhenEmpty("Name for this sound",Colours::grey);
    Component* c[]={&page,&box,&name,&save,&add,&up,&remove,&plug1,&show1,&plug2,&show2,&learn,&knobs,&prev,&next,&tap,&mute};
    for (auto* x : c) addAndMakeVisible(x);
    for (auto* b : {&page,&save,&add,&up,&remove,&plug1,&show1,&plug2,&show2,&learn,&prev,&next,&tap,&mute})
      b->setWantsKeyboardFocus(false);
    box.onChange=[this]{ if (box.getSelectedId()>0) apply(box.getText()); };
    page.onClick=[this]{ isLive=!isLive; layoutPage(); };
    save.onClick=[this]{ auto n=File::createLegalFileName(name.getText().trim()); if (n.isEmpty()) return;
      rig.snapshot()->writeTo(dataDir().getChildFile(n+".xml")); refill(); box.setText(n,dontSendNotification); };
    add.onClick=[this]{ if (box.getText().isNotEmpty()) { live.add(box.getText()); pos=live.size()-1; store(); } };
    up.onClick=[this]{ if (pos>0) { live.move(pos,pos-1); --pos; store(); } };
    remove.onClick=[this]{ live.remove(pos); pos=jmax(0,pos-1); store(); };
    plug1.onClick=[this]{ choose(0); }; plug2.onClick=[this]{ choose(1); };
    show1.onClick=[this]{ show(0); }; show2.onClick=[this]{ show(1); };
    learn.onClick=[this]{ learning=0; learn.setButtonText("Press switch for Next"); };
    prev.onClick=[this]{ act(1); }; next.onClick=[this]{ act(0); }; tap.onClick=[this]{ act(2); }; mute.onClick=[this]{ act(3); };
    rig.closeWindows=[this]{ win[0].reset(); win[1].reset(); };
    refill(); setWantsKeyboardFocus(true); setSize(520,760); startTimerHz(30);
  }
  ~Editor() override { rig.closeWindows=nullptr; }
  bool keyPressed(const KeyPress& k) override {
    const int c=k.getKeyCode();
    if (c==KeyPress::pageDownKey||c==KeyPress::rightKey||c==KeyPress::downKey) act(0);
    else if (c==KeyPress::pageUpKey||c==KeyPress::leftKey||c==KeyPress::upKey) act(1);
    else if (c>='1'&&c<='4') act(4+c-'1'); else if (c=='T') act(2); else if (c==KeyPress::spaceKey) act(3); else return false;
    return true;
  }
  void paint(Graphics& g) override {
    g.fillAll(Colour(0xff1d2433));
    if (!isLive) return;
    auto body=getLocalBounds().withTrimmedTop(50).reduced(20).toFloat();
    g.setGradientFill(ColourGradient(Colour(0xff5b6fa8),0,body.getY(),Colour(0xff2b3449),0,body.getBottom(),false));
    g.fillRoundedRectangle(body,28);
    auto screen=body.reduced(24).removeFromTop(260);
    g.setColour(Colour(0xff0f1a14)); g.fillRoundedRectangle(screen,12);
    g.setColour(Colour(0xff8dffb0));
    auto t=screen.toNearestInt().reduced(14);
    g.setFont(28); g.drawText(live.isEmpty()?"-":String(pos+1)+" / "+String(live.size()),t.removeFromTop(40),Justification::centred);
    g.setFont(36); g.drawFittedText(live.isEmpty()?"Add sounds in Studio":live[pos],t.removeFromTop(150),Justification::centred,3);
    g.setFont(20); g.drawText(ampNames()[roundToInt(rig.p("amp"))]+"   "+String(roundToInt(rig.p("bpm")))+" BPM",t.removeFromTop(30),Justification::centred);
    g.drawText(pos+1<live.size()?"Next: "+live[pos+1]:String(),t,Justification::centred);
    g.setColour(rig.p("mute")>.5f?Colours::red:Colours::lime);
    g.fillEllipse(body.getCentreX()-9,screen.getBottom()+24,18,18);
  }
  void resized() override { layoutPage(); }
private:
  void nameButtons() { for (int i=0;i<4;++i) ampBtn[i].setButtonText(amps[quick[i]-1].name); }
  void layoutPage() {
    for (auto* x : getChildren()) x->setVisible(!isLive);
    for (Component* x : {(Component*)&page,(Component*)&prev,(Component*)&next,(Component*)&tap,(Component*)&mute}) x->setVisible(true);
    auto a=getLocalBounds().reduced(6);
    page.setButtonText(isLive?"Studio":"Live page"); page.setBounds(a.removeFromTop(36));
    if (isLive) {
      auto f=a.reduced(40).removeFromBottom(310);
      auto ar=f.removeFromTop(70); int left=4;
      for (auto& b : ampBtn) b.setBounds(ar.removeFromLeft(ar.getWidth()/left--).reduced(4));
      auto top=f.removeFromTop(120);
      tap.setBounds(top.removeFromLeft(top.getWidth()/2).reduced(12)); mute.setBounds(top.reduced(12));
      prev.setBounds(f.removeFromLeft(f.getWidth()/2).reduced(12)); next.setBounds(f.reduced(12));
      grabKeyboardFocus();
    } else {
      for (Component* x : {(Component*)&prev,(Component*)&next,(Component*)&tap,(Component*)&mute}) x->setVisible(false);
      auto row=[&](std::initializer_list<Component*> l) { auto r=a.removeFromTop(34); int n=(int)l.size();
        for (auto* x : l) x->setBounds(r.removeFromLeft(r.getWidth()/n--).reduced(2)); };
      row({&box}); row({&name,&save}); row({&add,&up,&remove}); row({&plug1,&show1}); row({&plug2,&show2}); row({&learn}); row({&assign}); for (auto& b : ampBtn) b.setVisible(false);
      knobs.setBounds(a);
    }
    repaint();
  }
  void refill() {
    box.clear(dontSendNotification); int id=1;
    for (auto& q : presets) box.addItem(q.name,id++);
    for (auto& f : dataDir().findChildFiles(File::findFiles,false,"*.xml")) box.addItem(f.getFileNameWithoutExtension(),id++);
  }
  void apply(const String& n) {
    for (int i=0;i<8;++i) if (n==presets[i].name) { rig.slot[0].on=rig.slot[1].on=false; rig.load(i); return; }
    if (auto x=parseXML(dataDir().getChildFile(n+".xml"))) rig.restore(*x,true);
  }
  void go(int i) { if (!isPositiveAndBelow(i,live.size())) return; pos=i; apply(live[pos]); box.setText(live[pos],dontSendNotification); repaint(); }
  void store() { dataDir().getChildFile("live.txt").replaceWithText(live.joinIntoString("\n")); repaint(); }
  void act(int a) {
    if (a==0) go(pos+1); else if (a==1) go(pos-1);
    else if (a>=4) rig.set("amp",(float)quick[a-4]);
    else if (a==3) rig.set("mute",rig.p("mute")>.5f?0.f:1.f);
    else { const double now=Time::getMillisecondCounterHiRes(), gap=now-last; last=now;
      if (gap>300&&gap<1500) rig.set("bpm",(float)(60000/gap)); }
    repaint();
  }
  void timerCallback() override {
    const int e=rig.midiEvent.exchange(-1);
    for (int i=0;i<4;++i) ampBtn[i].setToggleState(roundToInt(rig.p("amp"))==quick[i],dontSendNotification);
    if (e>=1000) go(e-1000);
    else if (e>=0 && learning>=0) {
      cc[learning]=e; const char* n[]={"Previous","Tap","Mute"};
      if (learning<3) learn.setButtonText(String("Press switch for ")+n[learning++]);
      else { learning=-1; learn.setButtonText("Learn MIDI switches");
        dataDir().getChildFile("midi.txt").replaceWithText(String(cc[0])+" "+String(cc[1])+" "+String(cc[2])+" "+String(cc[3])); }
    }
    else if (e>=84 && e<=87) act(4+e-84);
    else if (e>=0) for (int i=0;i<4;++i) if (cc[i]==e) { act(i); break; }
    if (isLive) repaint();
  }
  void choose(int i) {
    chooser=std::make_unique<FileChooser>("Choose a VST3 plugin",File("C:\\Program Files\\Common Files\\VST3"),"*.vst3");
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectDirectories,
      [this,i](const FileChooser& fc) {
        auto f=fc.getResult(); if (f==File() || f.getFileName().startsWith("Worship Rig")) return;
        VST3PluginFormat format; OwnedArray<PluginDescription> found; format.findAllTypesForFile(found,f.getFullPathName());
        if (found.size()>0 && rig.loadPlugin(i,*found[0])) show(i); });
  }
  void show(int i) {
    if (win[i]) { win[i]->setVisible(true); return; }
    if (rig.slot[i].fx) if (auto* e=rig.slot[i].fx->createEditorIfNeeded()) win[i]=std::make_unique<PluginWindow>(e);
  }
  Rig& rig; GenericAudioProcessorEditor knobs; ComboBox box; TextEditor name;
  TextButton page, save{"Save sound"}, add{"Add to live"}, up{"Move earlier"}, remove{"Remove from live"},
    plug1{"Load plugin (before)"}, show1{"Open"}, plug2{"Load plugin (after)"}, show2{"Open"}, learn{"Learn MIDI switches"},
    prev{"< Previous"}, next{"Next >"}, tap{"Tap tempo"}, mute{"Mute"};
  std::unique_ptr<FileChooser> chooser; std::unique_ptr<PluginWindow> win[2];
  TextButton ampBtn[4]; ComboBox assign; int quick[4];
  StringArray live; int pos=0, learning=-1, cc[4]; bool isLive=false; double last=0;
};
AudioProcessorEditor* Rig::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Rig(); }
