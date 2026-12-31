    bool showChanges=false;
    static Rect diagButton(int i){
        return {12.f+128.f*(i%3),140.f+25.f*(i/3),124.f,21.f};
    }
    std::string diagText(int i)const{
        static constexpr loc::Phrase words[]{
            {"","导出诊断","Export report","診断を保存","진단 내보내기","Xuất chẩn đoán"},
            {"","打开目录","Open folder","フォルダー","폴더 열기","Mở thư mục"},
            {"","下次安全启动","Safe next start","次回安全起動","다음 안전 시작","Khởi động an toàn"},
            {"","GitHub 反馈","GitHub issues","問題を報告","GitHub 제보","Báo lỗi GitHub"},
            {"","手动检查更新","Check releases","更新を確認","업데이트 확인","Xem bản cập nhật"},
            {"","更新记录","Changes","変更履歴","변경 기록","Thay đổi"},
            {"","信号单位","Signal unit","信号単位","신호 단위","Đơn vị"},
            {"","农场范围","Farm area","農場範囲","농장 범위","Phạm vi"},
            {"","性能采样","Sampling","計測","성능 측정","Đo hiệu suất"},
            {"","分项性能","Timings","計測結果","성능 보기","Hiệu suất"},
            {"","采样次数 · 平均 / 峰值","Samples · mean / peak","回数 · 平均 / 最大","횟수 · 평균 / 최대","Số mẫu · TB / đỉnh"},
            {"","仅导出本机统计，反馈时请附截图","Local data only. Attach a screenshot to issues.","ローカル保存のみ。報告には画像を添付","로컬 저장만 합니다. 제보 시 스크린샷 첨부","Chỉ lưu cục bộ. Hãy kèm ảnh khi báo lỗi"},
            {"","已导出到数据目录","Report saved in data folder","保存しました","저장 완료","Đã lưu báo cáo"},
            {"","操作失败","Action failed","操作失敗","작업 실패","Thao tác thất bại"},
            {"","村庄诊断与固定目标 · 自定义血条","Village diagnostics, pins and health bars","村の診断・固定・体力バー","마을 진단, 고정 및 체력 표시","Làng, ghim và thanh máu"},
            {"","容器分类 · 脉冲与产量 · 农场统计","Sorting, pulses, output and crops","分類・パルス・生産量・作物","분류, 펄스, 생산량 및 작물","Phân loại, xung, sản lượng và cây trồng"},
            {"","设置搜索、收藏和撤销 · 诊断报告","Search, favorites, undo and reports","検索・お気に入り・取消・診断","검색, 즐겨찾기, 실행 취소 및 진단","Tìm kiếm, yêu thích, hoàn tác và báo cáo"},
            {"","上次退出未确认","Last exit unconfirmed","前回の終了は未確認","이전 종료 미확인","Chưa xác nhận lần thoát trước"},
            {"","安全模式","Safe mode","セーフモード","안전 모드","Chế độ an toàn"},
            {"","帧间隔 >100 ms","Frame gaps >100 ms","フレーム間隔 >100 ms","프레임 간격 >100 ms","Khoảng khung >100 ms"},
            {"","帧间隔包含游戏等待，空闲时可能因节能降帧","Frame gaps include game waits and idle throttling","フレーム間隔には待機や省電力による遅延を含みます","프레임 간격에는 대기와 절전 지연도 포함돼요","Khoảng khung gồm thời gian chờ và tiết kiệm điện"},
            {"","当前约 10 帧，移动鼠标可检查帧率是否恢复","Near 10 FPS. Move the mouse to check recovery.","約10 FPSです。マウスを動かして確認","약 10 FPS 감지. 마우스를 움직여 보세요","Gần 10 FPS. Thử di chuột để kiểm tra."}
        };
        return std::string(words[i].get(draft.display.language));
    }
    template<class Fill,class Label,class ButtonDraw,class RawLabel>
    void drawDiagnostics(Fill rect,Label label,ButtonDraw button,RawLabel raw,std::string& hint){
        auto const& t=draft.display.tools;
        bool safeStart=false;
        auto line=[&](Rect r,std::string const& s){label(geo.map(r),s,0xc3e5ed,false,.88f);};
        if(showChanges){
            line({12,56,378,17},"ContainerPeek 3.0.1   /   MC 1.26.60");
            for(int i=0;i<3;++i)line({12,76.f+i*19,378,17},diagText(14+i));
        }
#ifdef LL_PLAT_C
        else{
            std::string title="3.0.1   "+diagText(10);
            if(diag30::safe.load())title+="   "+diagText(18);
            else if(diag30::previous)title+="   "+diagText(17);
            line({12,56,378,17},title);
            for(int i=0;i<5;++i)line({12.f+(i%2)*192,76.f+i/2*19,187,17},diag30::metric(i));
            if(t.on(51)){
                line({204,114,187,17},diagText(19)+"  "+std::to_string(timing::slow[timing::PaintInterval].load()));
                requestMenuRefresh(1000);
            }
        }
        safeStart=diag30::queued;
#endif
        for(int i=0;i<9;++i){
            auto s=diagText(i==5 && showChanges?9:i);
            if(i==6)s+=t.signalUnits==1?" GT":t.signalUnits==2?" RT":" ms";
            if(i==7)s+=t.farmRange?" 5×5":" 9×9";
            if(i==8)s+=t.on(51)?" ON":" OFF";
            button(geo.map(diagButton(i)),s,(i==2 && safeStart) || (i==8 && t.on(51)));
        }
        hint=diagText(11);
#ifdef LL_PLAT_C
        if(!showChanges && t.on(51) && timing::slow[timing::PaintInterval].load() && advanced.message.empty())hint=diagText(cadence.slow?21:20);
#endif
    }
    void clickDiagnostics(Pointer p,int wheel){
        if(wheel)return;
        auto& t=draft.display.tools;
        for(int i=0;i<9;++i)if(diagButton(i).hit(p)){
            bool ok=true;
            advanced.message.clear();
            if(i==5)showChanges=!showChanges;
            if(i==6)t.signalUnits=(t.signalUnits+1)%3;
            if(i==7){advanced.focusParent=AdvancedPage::diagnosticsTab;advanced.tab=AdvancedPage::focusTab;}
            if(i==8)t.flip(51);
#ifdef LL_PLAT_C
            if(i==0){ok=diag30::report();if(ok)advanced.message=diagText(12);}
            if(i==1)ok=diag30::open(0);
            if(i==2)ok=diag30::schedule(!diag30::queued);
            if(i==3 || i==4)ok=diag30::open(i-2);
#endif
            if(!ok)advanced.message=diagText(13);
            requestMenuRefresh(16);return;
        }
    }
