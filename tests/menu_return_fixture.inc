    {
        // An OS click can begin and finish between two game frames. Exercise
        // the fallback independently of Windows and without moving a cursor.
        using namespace std::chrono_literals;
        timing::reset();
        auto point=Pointer{box.x+6,box.y+6};
        auto outside=Pointer{box.x-40,box.y};
        for(int trial=0;trial<30;++trial){
            test.cancelPress.record(point);
            test.cancelPress.released(outside);
            renderPause();
            assert(!test.opened);
            test.cancelPress.record(point);
            test.cancelPress.released(point);
            std::this_thread::sleep_for(38ms);
            renderPause();
            assert(test.opened && test.pending.empty() && !ev.stopped);
            auto advanced=test.geo.map(Adv::entry);
            auto tap=Pointer{advanced.x+5,advanced.y+5};
            simulatedCursor=WindowPointer{outside,false};
            renderPause();
            if(!trial){
                // A press arriving during the native pass must wait for the
                // next input pass. It cannot alter the page being submitted.
                auto& options=test.draft.display.tools;
                auto flags=options.flags;
                options.flags|=peek::extra::bit(51);
                auto& samples=peek::perf209::buckets[peek::perf209::Menu].count;
                auto count=samples.load();
                ctx.text.clear();ctx.glyphs.clear();ctx.rects=0;
                test.beforePause(ev,"pause_screen");
                assert(!ev.stopped && !test.leftWasDown && ctx.text.empty() && samples.load()==count);
                simulatedCursor=WindowPointer{tap,true};
                test.pause(ev,"pause_screen");
                assert(!test.leftWasDown && !test.advanced.active && !ctx.text.empty());
                assert(samples.load()==count+1 && test.pending.empty());
                options.flags=flags;
                simulatedCursor=WindowPointer{outside,false};
                renderPause();
            }
            test.cancelPress.record(tap);
            test.cancelPress.released(outside);
            std::this_thread::sleep_for(38ms);
            renderPause();assert(!test.advanced.active);
            // Discard a real but unfinished candidate on focus loss,
            // including when no paint ran during the background interval.
            test.cancelPress.record(tap);
            simulatedForeground=false;
            ll::event::MouseInputEvent stale{1,1,int(tap.x*4),int(tap.y*4)};
            test.mouse(stale);assert(stale.stopped);
            simulatedForeground=true;
            renderPause();assert(!test.advanced.active && test.opened);
            test.cancelPress.record(tap);test.cancelPress.released(tap);
            std::this_thread::sleep_for(38ms);
            renderPause();assert(test.advanced.active);
            renderPause();assert(test.advanced.active && test.pending.empty());
            simulatedCursor.reset();
            clickPause(test.geo.map(Adv::back));assert(!test.advanced.active);
            control(Cancel);assert(!test.opened);
            renderPause();
            assert(!test.opened && !ev.stopped);
        }
        assert(timing::events[timing::Entry]==30 && timing::events[timing::Recovery]==60);
        assert(timing::events[timing::DragRejected]==60 && timing::events[timing::FocusLost]==30);
        for(auto stage:{timing::CancelSettings,timing::ClosePass,timing::NativePass,timing::NextPause})
            assert(timing::samples[stage].count==30);
        auto start=Clock::now();
        timing::Return probe;
        probe.finish(start,start+1ms);
        probe.after(start+4ms);
        probe.next(start+104ms);probe.next(start+800ms);
        assert(timing::slow[timing::NextPause]>=1 && timing::samples[timing::NextPause].count==31);
        std::ostringstream exportText;
        timing::write(exportText);
        assert(exportText.str().find("ToNextPause 31 ")!=std::string::npos);
        timing::reset();
        std::cout<<"PASS: native pause render, opaque overlay, one input and timing pass, no duplicate after draw\n";
        std::cout<<"PASS: 30 pause returns, 60 short presses, 60 rejected drags, 30 focus-loss drops and isolated timing stages\n";
    }
