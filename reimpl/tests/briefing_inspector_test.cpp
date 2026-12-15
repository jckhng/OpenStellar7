#include "briefing_inspector.hpp"
#include "playable_menu_dialog.hpp"
#include "gameplay_asset_loader.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace stellar7;
constexpr std::uint16_t back=0xa800, front=0xa000;
void require(bool passed, const char* message) {
    if (!passed) { throw std::runtime_error(message); }
}

void occlusion(GameplayAssets assets) {
    // Deliberately submit the farther face last, as a painter's sort can do for overlapping groups.
    auto& mesh=assets.models.at(1);
    auto& groups=mesh.lods.back().groups;
    ModelGroup group{};
    group.animationOffset=-1;
    group.vertices={{-100,-100,-100},{100,-100,-100},{100,-100,100},{-100,-100,100},
                    {-100,100,-100},{100,100,-100},{100,100,100},{-100,100,100}};
    ModelPrimitive primitive{};
    primitive.shapes={{0x80,{10},0,{4,5,6,7}},{0x80,{11},0,{0,1,2,3}}};
    group.primitives={primitive};
    groups={group};
    IndexedScreen frame{std::vector<std::uint8_t>(320*200),assets.uiPalette};
    frame.palette[10]={255,0,0};
    frame.palette[11]={0,255,0};
    BriefingInspector viewer;
    const BriefingSnapshot model{1,1,0,256,2000,0,{},{}};
    viewer.select(model);
    viewer.begin(BriefingInspector::Drag::orbit,152,66);
    viewer.move(132,66);
    viewer.cancel();
    auto pixels=renderWorldPresentation(frame,1);
    viewer.render(pixels,frame,assets,model,1,{});
    const auto center=pixels[72*320+173];
    require((center&0xff0000)!=0 && (center&0xff00)==0,"rear polygon covered front polygon");
}

void exercise(const GameplayAssets& assets, const char* output) {
    IndexedPages pages;
    CockpitSettings settings{};
    auto scores=assets.highscoreTable.value();
    WorldPresentationCapture capture;
    PlayableMenuDialog faithful(PlayableMenuPage::briefing,assets,NativePointerCapability::portablePointer,
        NativeDetailCapability::fullRange,NativeMenuFeatures::releaseMenus);
    require(!faithful.briefingPresentation(),"faithful player received inspector state");
    PlayableMenuDialog dialog(PlayableMenuPage::briefing,assets,NativePointerCapability::portablePointer,
        NativeDetailCapability::fullRange,NativeMenuFeatures::enhancedMenus);
    const auto navigate=[&](BriefingAction action) {
        NativeMenuInput input;
        input.briefing=action;
        require(dialog.advance(input,settings,scores,nullptr)==MenuDialogResult::pending,"navigation left briefing");
    };
    BriefingInspector viewer;
    navigate(BriefingAction::previous);
    for (std::size_t page=0;page<briefingPageCount;++page) {
        dialog.paint(pages,assets,settings,scores,back,front);
        const IndexedScreen frame{pages.snapshot(front),assets.uiPalette,dialog.briefingPresentation()};
        const auto& snapshot=*frame.presentation->briefing;
        require(snapshot.page==page,"wrong briefing page");
        viewer.select(snapshot);
        const bool visible=page>=1 && page<=15 && page!=6;
        require(viewer.active()==visible && !viewer.expanded(),"wrong inspection state after navigation");
        for (const unsigned scale:{1u,2u,4u}) {
            const auto original=renderWorldPresentation(frame,scale);
            const auto draw=[&]() {
                auto result=original;
                viewer.render(result,frame,assets,snapshot,scale,snapshot.cursor);
                return result;
            };
            const auto normal=draw();
            if (!visible) {
                require(normal==original,"inspector replaced a hidden or text-only model");
                continue;
            }
            require(normal!=original,"missing model overlay");
            for (std::size_t i=0;i<normal.size();++i) {
                if (normal[i]!=original[i]) {
                    require(viewer.contains(i/scale%320,i/(320*scale*scale)),"inspection changed the dossier outside its pane");
                }
            }
            if (scale==1) {
                auto next=snapshot;
                viewer.toggleRotation();
                next.yaw+=8192;
                viewer.select(next);
                require(draw()==normal,"paused model followed the original clock");
                viewer.toggleRotation();
                for (int turn=0;turn<32;++turn) {
                    next.yaw+=2048;
                    viewer.select(next);
                    viewer.advance(0.02);
                    const auto rotated=draw();
                    if (turn==0) { require(rotated!=normal,"spin did not resume"); }
                    for (int x=50;x<=295;++x) {
                        require(rotated[109*320+x]==normal[109*320+x],"auto rotation clipped at the bottom");
                    }
                }
                viewer.select(snapshot);
                viewer.reset();
                viewer.begin(BriefingInspector::Drag::orbit,152,66);
                viewer.move(152,44);
                viewer.cancel();
                const auto low=draw();
                viewer.begin(BriefingInspector::Drag::orbit,152,66);
                viewer.move(152,36);
                viewer.cancel();
                require(draw()==low,"camera exposed the missing underside");
                viewer.reset();
                if (snapshot.type==11 || snapshot.type==44 || snapshot.type==25) {
                    const int cycle=snapshot.type==25 ? 6 : 8;
                    viewer.toggleRotation();
                    auto previous=normal;
                    for (int pose=1;pose<=cycle;++pose) {
                        viewer.advance(0.1);
                        const auto changed=draw();
                        require(changed!=previous,"animated model froze when rotation stopped");
                        previous=changed;
                    }
                    require(previous==normal,"animated model failed to loop");
                    viewer.reset();
                }
            }
            viewer.begin(BriefingInspector::Drag::orbit,152,66);
            viewer.move(189,81);
            viewer.release();
            require(draw()!=normal,"drag did not rotate the model");
            viewer.reset();
            viewer.wheel(3);
            viewer.advance(0.1);
            require(draw()!=normal,"wheel did not zoom");
            viewer.reset();
            viewer.begin(BriefingInspector::Drag::pan,151,70);
            viewer.move(170,71);
            viewer.cancel();
            require(!viewer.dragging() && draw()!=normal,"pan or focus cancellation failed");
            viewer.reset();
            require(draw()==normal,"reset failed to restore original camera");
            viewer.toggleExpanded();
            const auto expanded=draw();
            require(viewer.contains(0,0) && expanded!=normal,"expand failed");
            if (output && scale==4) {
                for (const auto* pixels:{&normal,&expanded}) {
                    const auto name=std::to_string(page)+(pixels==&normal ? "-panel.ppm" : "-full.ppm");
                    std::ofstream file(std::filesystem::path(output)/name,std::ios::binary);
                    file<<"P6\n1280 800\n255\n";
                    for (auto pixel:*pixels) {
                        for (int shift:{16,8,0}) { file.put(static_cast<char>(pixel>>shift)); }
                    }
                    require(bool(file),"preview write failed");
                }
            }
            viewer.toggleExpanded();
        }
        require(pages.snapshot(front)==frame.pixels,"inspector mutated indexed pixels");
        if (page==11 || page==13) {
            // Run through obstacle substitutions and the fuel bay light sequence.
            BriefingViewer source(assets);
            source.select(page,assets);
            const int polls=page==11 ? 768 : 128;
            for (int i=0;i<polls;++i) {
                source.poll(assets,back);
                if (page==11 && i%128!=0) { continue; }
                const auto current=source.snapshot(page,snapshot.cursor);
                viewer.select(current);
                auto pixels=renderWorldPresentation(frame,1);
                viewer.render(pixels,frame,assets,current,1,current.cursor);
            }
        }
        navigate(BriefingAction::next);
    }
    navigate(BriefingAction::previous);
    dialog.paint(pages,assets,settings,scores,back,front);
    require(dialog.briefingPresentation()->briefing->page==briefingPageCount-2,"previous failed");
}
}

int main(int argc, char** argv) {
    if (argc<2 || argc>3) { return 2; }
    try {
        const auto root=std::filesystem::u8path(argv[1]);
        const auto files=resolveNativeData(root);
        if (!files.validation.ok) { throw std::runtime_error(files.validation.message); }
        HighscoreTable profile({},{});
        profile.setConfiguration(CockpitSettings{81,{1,0,0,1,0,0}});
        const auto assets=loadGameplayAssets(root,{},{},profile,&files);
        occlusion(assets);
        exercise(assets,argc==3 ? argv[2] : nullptr);
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
