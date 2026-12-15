#include "playable_startup_resources.hpp"
#include "playable_campaign_comparison.hpp"
#include "gameplay_controls.hpp"
#include "failure_page.hpp"
#include <iostream>

namespace {
using namespace stellar7;
using test::requireCampaignComparison;
void run(const std::filesystem::path& root) {
    auto assets=naturalRoute::assets(root);
    const auto art=decodeNativeStartupAssets(naturalRoute::read(root/"STELART.RES"));
    const auto vga=decodeTaggedPayloads(naturalRoute::read(root/"STELLAR.RES"),{'V','G','A',':'});
    RecoveredFrontend frontend(assets,art,decodeFrameCopyProfile(vga.at(0)),257,{},CampaignExecution::playable,
        NativePointerCapability::portablePointer,static_cast<NativeMenuFeatures>(static_cast<unsigned>(NativeMenuFeatures::fullGraphicDetail)
            |static_cast<unsigned>(NativeMenuFeatures::joystickControls)));
    // Two idle polls put the first music callback inside the black palette upload.
    constexpr unsigned idlePolls=2;
    unsigned polls=0;
    const NativeStartupMenuResourcesRun* preferences=nullptr;
    for(unsigned call=0;!frontend.session()&&call<10000;++call) {
        NativeMenuInput input;
        if(frontend.startup().phase()==NativeStartupPhase::awaitingMenuDecision) {input.confirm=polls++==idlePolls;}
        preferences=frontend.startup().recoveredMenuResources();
        frontend.advanceStartup(input);
    }
    requireCampaignComparison(frontend.session()!=nullptr,"keyboard test missed Begin");
    const auto* loader=frontend.session()->recoveredLevel1Loader();
    requireCampaignComparison(loader && loader->blackPalette
        && loader->blackPalette->work.timing.total.elapsedCycles>120000
        && loader->blackPalette->work.timing.callbacks.size()==1,
        "Begin missed the music callback spanning the first retrace");
    for(unsigned i=0;i<3;++i) {frontend.advanceGameplay({});}
    const auto* owner=frontend.session();const auto* synth=&owner->synth();
    const auto poll=[&](GameplayInput input=GameplayInput{}) {
        const auto before=frontend.elapsedSamples();
        const auto result=frontend.advanceGameplay(input);
        requireCampaignComparison(result.firstSample==before&&before+result.samples.size()==frontend.elapsedSamples(),"control lost PCM epoch");
        requireCampaignComparison(frontend.session()==owner&&&owner->synth()==synth,"control replaced retained owners");
        return result;
    };
    const auto command=[&](GameplaySystemAction action) {GameplayInput input;input.systemAction=action;return poll(input);};
    const auto key=[&](std::uint8_t scan,bool alt=false) {
        const auto action=gameplayControlKey(scan,alt,false,false,false);
        requireCampaignComparison(action!=GameplaySystemAction::none,"key has no gameplay consumer");
        return command(action);
    };
    requireCampaignComparison(gameplayControlKey(0x2c,false,false,false,true)==GameplaySystemAction::none
        &&gameplayControlKey(0x2c,true,false,false,false)==GameplaySystemAction::none
        &&gameplayControlKey(0x1f,true,false,false,false)==GameplaySystemAction::toggleSounds
        &&gameplayControlKey(0x24,false,true,false,false)==GameplaySystemAction::toggleJoystick
        &&gameplayControlKey(0x19,true,false,false,false)==GameplaySystemAction::pause,
        "command repeat/modifier precedence changed");
    const auto tick=owner->model().level2LoopTick();
    key(0x2c);
    requireCampaignComparison(owner->model().mainViewScale()==512&&owner->model().level2LoopTick()==tick+1,"Z lost completed-frame4x projection");
    poll();
    auto normal=owner->model();normal.togglePlayableZoom();
    const auto zoomed=renderPlayableLevel2ViewportIndexed(assets,owner->model());
    const auto wide=renderPlayableLevel2ViewportIndexed(assets,normal);
    requireCampaignComparison(zoomed.pixels!=wide.pixels,"Z changed state but not rendered pixels");
    for(std::size_t i=0;i<wide.pixels.size();++i) {
        const auto x=i%320,y=i/320;
        if(x<24||x>294||y<24||y>145) {requireCampaignComparison(zoomed.pixels[i]==wide.pixels[i],"zoom changed cockpit/HUD pixels");}
    }
    key(0x2c);requireCampaignComparison(owner->model().mainViewScale()==128,"second Z failed to restore projection");
    key(0x2c);poll(); //Pause/return must retain zoom.
    const auto checkDialog=[&](const NativeSessionDelivery& delivery,std::string_view heading,
        std::string_view selected,MenuWidgetState state=MenuWidgetState::released) {
        const auto& pixels=delivery.presentations.back().indexed.pixels;
        const auto& font=assets.titleFont;
        const bool pause=selected=="CONTINUE";
        const auto checkText=[&](std::string_view label,int x,int y,bool inset) {
            // Composite the two DOS ink passes before checking overlapping glyph pixels.
            std::array<std::uint8_t,320*7> mask{};
            for(int pass=0;pass<=(inset?1:0);++pass) {
                int left=x+pass;
                for(const auto c:label) {
                    const auto& glyph=font.glyphs.at(c-font.firstCharacter);
                    for(int row=0;row<font.height;++row) {
                        for(int col=0;col<glyph.width;++col) {
                            if(glyph.pixels[row*glyph.width+col]) {
                                mask[(row+pass)*320+left+col]=pass==0?128:156;
                            }
                        }
                    }
                    left+=glyph.width;
                }
            }
            for(std::size_t i=0;i<mask.size();++i) {
                if(mask[i] && !(pause && inset && i/320+y>=94 && i%320>=161 && i%320<177)) {
                    requireCampaignComparison(pixels[320*y+i]==mask[i],"incorrect DOS dialog text position or ink");
                }
            }
        };
        checkText(heading,161-static_cast<int>(heading.size())*4,pause?65:45,false);
        // On the two-button dialogs inspect the label clear of the cursor.
        if(pause) {
            checkText("CONTINUE",128,90,true);
        } else if(selected=="YES") {
            checkText("NO",152,114,true);
        } else {
            checkText("YES",148,70,true);
        }
        if(state==MenuWidgetState::pressed) {
            const auto& side=assets.artGroups.at(0).at(11);
            const int x=pause?110:114;
            const int y=pause?90:selected=="YES"?77:108;
            for(int row=0;row<side.height;++row) {
                for(int col=0;col<side.width;++col) {
                    const auto ink=side.pixels[row*side.width+col];
                    if(ink) {
                        requireCampaignComparison(pixels[(y+row)*320+x+col]==ink,"missing pressed dialog side");
                    }
                }
            }
        }
    };
    checkDialog(key(0x19),"GAME PAUSED","CONTINUE");
    requireCampaignComparison(owner->gameplayPaused(),"P has no modal consumer");
    const auto frozenTick=owner->model().level2LoopTick();
    const auto frozenRng=owner->model().level2Rng();
    const auto frozenPlayer=test::campaignActorFields(owner->model().level2Player());
    const auto frozenActors=owner->model().level2Entities();
    const auto frozenTimers=owner->model().level1State().systemTimers();
    const auto pauseSamples=frontend.elapsedSamples();
    GameplayInput confirm;confirm.confirm=true;
    poll(confirm);requireCampaignComparison(owner->gameplayPaused(),"opening held P immediately dismissed pause");
    for(unsigned i=0;i<5;++i) {poll();}
    requireCampaignComparison(frontend.elapsedSamples()>pauseSamples&&owner->model().level2LoopTick()==frozenTick
        &&owner->model().level2Rng().calls()==frozenRng.calls()&&test::campaignActorFields(owner->model().level2Player())==frozenPlayer
        &&owner->model().level1State().systemTimers()==frozenTimers,"pause advanced world or stopped device time");
    test::compareCampaignRng(frozenRng,owner->model().level2Rng(),test::CampaignComparisonStage::boundary);
    for(std::size_t i=0;i<frozenActors.size();++i) {
        requireCampaignComparison(test::campaignActorFields(frozenActors[i])==test::campaignActorFields(owner->model().level2Entities().at(i)),"pause mutated physical actor");
    }
    checkDialog(poll(confirm),"GAME PAUSED","CONTINUE",MenuWidgetState::pressed);
    poll();requireCampaignComparison(!owner->gameplayPaused()&&owner->model().mainViewScale()==512,"pause lost zoom/return");
    poll();requireCampaignComparison(owner->model().level2LoopTick()==frozenTick+1,"pause lost adjacent frame");
    const auto setting=[&](std::size_t index) {return preferences->configuration.options.at(index);};
    const auto allocations=owner->synth().driverState().sequenceAllocations;
    key(0x3c);requireCampaignComparison(setting(2)==0&&setting(3)==0&&!owner->synth().driverState().sequenceSelected,"F2 failed to suspend both channels");
    key(0x1f,true);requireCampaignComparison(setting(2)==0&&setting(3)==1,"AltS toggled music or failed sounds");
    key(0x3c);requireCampaignComparison(setting(2)==0&&setting(3)==0,"F2 inverted mixed state instead of clearing both");
    key(0x3c);requireCampaignComparison(setting(2)==1&&setting(3)==1,"F2 did not enable both from OFF");
    key(0x32,true);requireCampaignComparison(setting(2)==0&&setting(3)==1,"AltM coupled sound effects");
    key(0x32,true);requireCampaignComparison(owner->synth().driverState().sequenceSelected
        &&owner->synth().driverState().sequenceAllocations==allocations,"audio toggle replaced retained music allocation");
    const auto mouse=setting(0);key(0x20,true);requireCampaignComparison(setting(0)==(mouse^1),"AltD failed canonical mouse setting");
    key(0x20,true);requireCampaignComparison(setting(0)==mouse,"AltD did not restore mouse");
    GameplayInput joystick;joystick.joystick=NativeJoystickSample{};joystick.systemAction=GameplaySystemAction::toggleJoystick;
    poll(joystick);requireCampaignComparison(setting(1)==0,"missing joystick was enabled");
    joystick.joystick=NativeJoystickSample{true,32767,32767,0,NativeJoystickPhase::sample};
    poll(joystick);requireCampaignComparison(setting(1)==1,"AltJ failed to enable connected primary stick");
    poll(joystick);requireCampaignComparison(setting(1)==0,"AltJ failed to disable primary stick");
    if(setting(0)!=0) {key(0x20,true);}
    key(0x19);poll();poll(confirm);
    GameplayInput lostFocus;lostFocus.pointer=NativePointerInput{{},false,false,NativePointerPhase::cancel};
    poll(lostFocus);poll();
    requireCampaignComparison(owner->gameplayPaused(),"focus cancellation accepted held confirmation with mouse disabled");
    poll(confirm);poll();
    key(0x01);poll();GameplayInput cancel;cancel.exit=true;poll(cancel);
    requireCampaignComparison(!owner->gameplayControlDialogActive()&&!owner->model().playableMissionAborted(),"Escape cancellation aborted mission");
    checkDialog(key(0x10,true),"QUIT TO DOS?","NO");poll();poll(cancel);requireCampaignComparison(!owner->gameplayControlDialogActive(),"quit cancellation stuck");
    const auto opening=key(0x01);
    const auto checkCursor=[&](const NativeSessionDelivery& delivery,const int x,const int y) {
        const auto& sprite=assets.artGroups.at(0).at(0);
        const auto& pixels=delivery.presentations.back().indexed.pixels;
        for(int row=0;row<sprite.height;++row) {
            for(int column=0;column<sprite.width;++column) {
                const auto color=sprite.pixels[row*sprite.width+column];
                if(color!=0) {
                    requireCampaignComparison(pixels[(y+row)*320+x+column]==color,"dialog cursor is off its target");
                }
            }
        }
    };
    checkDialog(opening,"EXIT THIS MISSION?","NO");
    checkCursor(opening,161,118);
    poll();
    GameplayInput selectYes;selectYes.forward=true;
    const auto yes=poll(selectYes);
    checkDialog(yes,"EXIT THIS MISSION?","YES");
    checkCursor(yes,161,74);
    poll();checkCursor(poll(selectYes),161,118);
    poll();checkDialog(poll(confirm),"EXIT THIS MISSION?","NO",MenuWidgetState::pressed);poll();
    requireCampaignComparison(!owner->model().playableMissionAborted()&&!owner->gameplayControlDialogActive(),"abort confirmation did not default to NO");
    key(0x20,true); // Enable mouse for the modal cursor and click route.
    const auto mouseOpening=key(0x01);
    requireCampaignComparison(mouseOpening.pointerPosition && mouseOpening.pointerPosition->x==161
        &&mouseOpening.pointerPosition->y==118,"opening did not synchronize mouse hotspot to No");
    GameplayInput hover;
    hover.pointer=NativePointerInput{{145,112},false,false,NativePointerPhase::sample};
    checkCursor(poll(hover),145,112);
    hover.pointer->primary=true;poll(hover);
    hover.pointer->primary=false;poll(hover);
    requireCampaignComparison(!owner->gameplayControlDialogActive()&&!owner->model().playableMissionAborted(),
        "clicking No did not return to gameplay");
    key(0x20,true);
    GameplayInput firing;firing.fire=true;poll(firing);
    key(0x32,true); //Abort with suspended music and active direct-effect history.
    key(0x01);poll();GameplayInput up;up.forward=true;poll(up);poll();poll(confirm);poll();
    requireCampaignComparison(owner->model().phase()==GameplayPhase::nativeMenu&&!owner->storyActive(),"confirmed abort missed menu or played defeat");
    poll(confirm);poll();
    for(unsigned i=0;i<10000 && owner->model().phase()!=GameplayPhase::playable;++i) {poll();}
    requireCampaignComparison(owner->model().phase()==GameplayPhase::playable&&owner->model().mainViewScale()==128
        &&!owner->model().playableMissionAborted(),"new Begin retained abort/zoom or failed to start");
    poll();poll();
    key(0x10,true);poll();poll(up);poll();
    checkDialog(poll(confirm),"QUIT TO DOS?","YES",MenuWidgetState::pressed);
    requireCampaignComparison(poll().exitRequested,"confirmed AltQ did not request orderly host exit");
    std::cout<<"Gameplay keyboard control integration PASS\n";
}
}
int main(int argc,char** argv) {
    if(argc!=2) {return 2;}
    try {run(argv[1]);return 0;}catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
