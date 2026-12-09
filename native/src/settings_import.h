// Strict user-import boundary; included inside namespace xfx in settings.cpp.
#pragma once

void SettingsStore::validate_import(const Settings& settings) {
    validate_settings(settings);
    HotkeySpec hotkey{};
    if(!parse_hotkey(settings.hotkey,&hotkey))throw std::invalid_argument("召唤快捷键格式无效，未导入。 ");
    if(static_cast<int>(settings.theme_mode)<0 || static_cast<int>(settings.theme_mode)>2 ||
       static_cast<int>(settings.ime_mode)<0 || static_cast<int>(settings.ime_mode)>3)
        throw std::invalid_argument("主题或输入法模式无效，未导入。");
    const auto modifier=[](const std::wstring& value) {
        if(value.empty())return UINT{0};
        HotkeySpec spec{};
        if(!parse_hotkey(value+L"+1",&spec) || spec.virtual_key!='1')throw std::invalid_argument("数字快捷键修饰键无效，未导入。");
        return spec.modifiers;
    };
    const UINT row=modifier(settings.slot_row_modifier),results=modifier(settings.result_digit_modifier);
    if((settings.show_slot_row && row==0) || (settings.result_digit_shortcut && results==0))
        throw std::invalid_argument("1–9已保留给第一排；请为第二排和搜索结果配置修饰键后再导入。");
    if(settings.show_slot_row && settings.result_digit_shortcut && row==results)
        throw std::invalid_argument("第二排与搜索结果快捷键冲突，未导入。");
}

Settings SettingsStore::load_import(const std::filesystem::path& path) {
    constexpr auto limit=4u*1024u*1024u;
    if(std::filesystem::file_size(path)>limit)throw std::invalid_argument("配置文件超过4MB，未导入。");
    std::ifstream input(path,std::ios::binary);
    if(!input)throw std::runtime_error("无法读取导入文件，当前配置已保留。");
    std::string raw;raw.resize(limit+1);input.read(raw.data(),static_cast<std::streamsize>(raw.size()));raw.resize(static_cast<size_t>(input.gcount()));
    if(input.bad() || raw.size()>limit)throw std::runtime_error("配置读取失败或过大，未导入。");
    std::wistringstream lines(decode_settings(raw));std::wstring line;
    const std::set<std::wstring> simple={L"ImeMode",L"ThemeMode",L"Hotkey",L"SlotRowModifier",L"ResultDigitModifier",L"CaptureDirectory"};
    const std::set<std::wstring> boolean={L"UseEnglishMode",L"FixedWindow",L"AutoClose",L"LightTheme",L"ResultDigitShortcut",L"DiagnosticLogging",L"ShowSlotRow",L"FullResolutionScreenshots",L"UseEnglishInputMethod"};
    const std::set<std::wstring> repeated={L"Favorite",L"Pinned",L"Recent",L"Alias",L"Override"};
    std::set<std::wstring> seen;size_t recognized=0;
    for(;std::getline(lines,line);) {
        if(!line.empty() && line.back()==L'\r')line.pop_back();
        if(line.empty() || line[0]==L'#' || line[0]==L';')continue;
        const auto equals=line.find(L'=');
        if(equals==std::wstring::npos)throw std::invalid_argument("配置行缺少等号，未导入。");
        const auto key=line.substr(0,equals),value=line.substr(equals+1);
        bool known=simple.count(key)||boolean.count(key)||repeated.count(key);bool multi=repeated.count(key)!=0;
        if(boolean.count(key) && value!=L"0" && value!=L"1")throw std::invalid_argument("开关配置必须是0或1，未导入。");
        if(key==L"Override" && value.find(L'\t')==std::wstring::npos)throw std::invalid_argument("效果覆盖记录格式无效，未导入。");
        auto index_key=[&](const wchar_t* prefix,int low,int high) {
            const std::wstring stem=prefix;
            if(key.rfind(stem,0)!=0)return false;
            const auto suffix=key.substr(stem.size());
            if(suffix.size()!=1 || suffix[0]<L'0'+low || suffix[0]>L'0'+high)
                throw std::invalid_argument("快捷槽索引无效，未导入。");
            return true;
        };
        // Most-specific prefixes first, matching the legacy reader.
        if(key==L"SlotButtonLabel") {
            if(value.size()<2 || value[0]<L'0' || value[0]>L'8' || value[1]!=L'=')throw std::invalid_argument("快捷槽备注索引无效，未导入。");
            if(!seen.insert(key+value.substr(0,1)).second)throw std::invalid_argument("重复快捷槽备注，未导入。");
            known=true;multi=true;
        } else if(!known && (index_key(L"RowSlotLabel",0,8)||index_key(L"RowSlot",0,8)||index_key(L"SlotLabel",1,9)||index_key(L"Slot",1,9)))known=true;
        if(!known)throw std::invalid_argument("文件包含不支持的配置项，未导入。请使用本插件导出的配置。");
        if(!multi && !seen.insert(key).second)throw std::invalid_argument("重复配置项，未导入。");
        ++recognized;
    }
    if(!recognized)throw std::invalid_argument("文件没有有效的插件配置，当前配置已保留。");
    // Decode exactly the bytes validated above, without a second path read / TOCTOU.
    auto settings=parse_settings_bytes(raw);
    validate_import(settings);
    return settings;
}
