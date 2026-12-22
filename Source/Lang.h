#pragma once

#include <JuceHeader.h>

//==============================================================================
// Kurisu 1.2 — EN/JP sentence localisation.
//
// Rule (Chris, 2026-12-20): SENTENCES localise; LABELS stay English in both
// languages (pedal names, knob labels, panel print — the BOSS Japan-domestic
// precedent). Only the strings in this table are sentences. Everything not in
// this table is a label and is written in English at the call site.
//
// Fix 28 exception (Chris's explicit call, 2026-12-20): six BUTTON names
// localise too — TUNER / METRONOME / EFFECTS / MONO / STEREO / CLOSE. They
// were the last controls whose text was set once at construction and never
// passed through this table; Chris asked for them in Japanese, and his call
// overrides the labels rule for these six.
//
// Fix 31: a seventh button joins them — ABOUT (について). It was missed by
// the Fix 28 audit precisely because it never entered this table at all:
// applyLanguage() set only its tooltip, so the audit (which swept table
// strings) could not see it. Lesson recorded in the playbook: audit
// setButtonText coverage, not just the table.
//
// This header is pure and GUI-free so the harness can verify the table.
//==============================================================================

enum class StrId
{
    calibrateLead,       // calibrate tooltip, lead channel
    calibrateClean,      // calibrate tooltip, clean channel
    trimTooltip,
    statusNoSignal,
    statusClipping,
    statusCalibrating,   // followed by " NN %"
    presetBoxTooltip,
    savePresetTooltip,
    deletePresetTooltip,
    irToggleTooltip,
    irSelectButton,      // "Select IR..."
    irFolderButton,      // "IR Folder..." — ORPHANED in Fix 33 (the header
                         // button was removed; the entry stays because this
                         // table is index-ordered — never renumber it)
    irChooserTitle,
    irMenuChooseFolder,  // popup item
    cabPrefix,           // "Cab IR: "
    tunerTooltip,
    effectsTooltip,
    aboutTooltip,
    presetsButton,       // "Presets"
    presetMenuOpenFolder,
    presetMenuExportOne,
    presetMenuExportAll,
    presetMenuImport,
    exportOneTitle,
    exportAllTitle,
    importTitle,
    importExistsTitle,   // alert title
    importExistsBody1,   // "'X' already exists..."
    importAsCopy,        // alert button
    cancel,
    tunerFooterMuted,
    tunerFooterLive,
    metroAccentPrefix,   // followed by ON/OFF
    modelMissingAmp,
    modelMissingBoost,
    modelMissingClean,
    aboutStory,
    aboutCredits,
    aboutLatest,
    aboutManual,         // "User Manual (PDF)" — the PDF word stays in both languages
    aboutKofi,
    aboutVersionPrefix,  // "Version "
    aboutMidiHeading,
    delaySyncHost,
    delaySyncMetro,
    delayTapTooltip,
    calibrateButton,     // Fix 27 localisation audit: the Calibrate action
    metroTooltip,        // Fix 27 localisation audit: the Metronome tooltip
    tunerButton,         // Fix 28: button names Chris asked to localise
    metroButton,         // Fix 28
    effectsButton,       // Fix 28
    monoButton,          // Fix 28
    stereoButton,        // Fix 28
    closeButton,         // Fix 28: the overlays' Close button
    aboutButton,         // Fix 31: the ABOUT button label (appended — no renumbering)
    deleteConfirmTitle,  // Fix 33: delete-preset confirmation (appended — no renumbering)
    deleteConfirmBody,   // Fix 33: follows the quoted preset name
    deleteConfirmButton, // Fix 33: the destructive button
    tunerMuteOn,         // Fix 38: the tuner overlay's MUTE state button
                         // (appended — no renumbering). The last two
                         // hardcoded-English overlay buttons join the
                         // table, same as the Fix 28 six before them.
    tunerMuteOff,        // Fix 38
    metroStart,          // Fix 38: the metronome overlay's START button
    metroStop,           // Fix 38: the metronome overlay's STOP button
    skinHeading,         // Kurisu 1.4: the About page's skin picker
                         // (appended — no renumbering). The skin names
                         // localise with it: they are picker entries,
                         // not panel print, so Chris approved them
                         // joining the table with the heading.
    skinNameBlackout,    // Kurisu 1.4
    skinNameSeigaiha,    // Kurisu 1.4
    skinNameClassic,     // Kurisu 1.4
    presetSectionFactory, // Fix 41: the preset dropdown's two section
                         // headings (appended — no renumbering)
    presetSectionUser,   // Fix 41
    updateAvailable,     // Fix 41: About page update status; "{v}" is
                         // replaced with the latest version number
    updateUpToDate,      // Fix 41
    numIds
};

inline const char* langStr (StrId id, bool jp)
{
    using S = StrId;
    switch (id)
    {
        case S::calibrateLead:    return jp ? "このチャンネルの調整がおすすめです — 一番強いパームミュートを弾いてください"
                                            : "Calibrate this channel for best results - play your hardest palm-muted chugs";
        case S::calibrateClean:   return jp ? "このチャンネルの調整がおすすめです — フルコードをストロークして響かせてください"
                                            : "Calibrate this channel for best results - strum full chords and let them ring";
        case S::trimTooltip:      return jp ? "入力トリム (dB) — ダブルクリックで値を入力"
                                            : "Input trim (dB) - double-click to type a value";
        case S::statusNoSignal:   return jp ? "信号なし" : "No signal";
        case S::statusClipping:   return jp ? "クリッピング!" : "Clipping!";
        case S::statusCalibrating:return jp ? "調整中" : "Calibrating";
        case S::presetBoxTooltip: return jp ? "プリセットを選んで読み込むか、名前を入力して保存"
                                            : "Pick a preset to load it, or type a name and save";
        case S::savePresetTooltip:return jp ? "プリセットを保存" : "Save preset";
        case S::deletePresetTooltip:return jp ? "プリセットを削除" : "Delete preset";
        case S::irToggleTooltip:  return jp ? "キャブIR のオン/オフ" : "Cab IR on/off";
        case S::irSelectButton:   return jp ? "IRを選ぶ..." : "Select IR...";
        case S::irFolderButton:   return jp ? "IRフォルダ..." : "IR Folder...";
        case S::irChooserTitle:   return jp ? "インパルス応答のフォルダを選択" : "Choose a folder of impulse responses";
        case S::irMenuChooseFolder:return jp ? "IRフォルダを選ぶ..." : "Choose IR folder...";
        case S::cabPrefix:        return jp ? "キャブIR: " : "Cab IR: ";
        case S::tunerTooltip:     return jp ? "チューナー (開いている間は出力がミュートされます)"
                                            : "Tuner (mutes the output while open)";
        case S::effectsTooltip:   return jp ? "ペダルボードを開く" : "Open the pedalboard";
        case S::aboutTooltip:     return jp ? "Kurisu について" : "About Kurisu";
        case S::presetsButton:    return jp ? "プリセット" : "Presets";
        case S::presetMenuOpenFolder: return jp ? "プリセットフォルダを開く" : "Open preset folder";
        case S::presetMenuExportOne:  return jp ? "現在のプリセットを書き出す..." : "Export current preset...";
        case S::presetMenuExportAll:  return jp ? "全プリセットを書き出す..." : "Export all presets...";
        case S::presetMenuImport:     return jp ? "プリセットを読み込む..." : "Import preset...";
        case S::exportOneTitle:   return jp ? "プリセットを書き出す" : "Export preset";
        case S::exportAllTitle:   return jp ? "全プリセットを書き出すフォルダ" : "Export all presets to a folder";
        case S::importTitle:      return jp ? "プリセットを読み込む" : "Import preset";
        case S::importExistsTitle:return jp ? "プリセットは既にあります" : "Preset already exists";
        case S::importExistsBody1:return jp ? "というプリセットは既にあります。コピーとして読み込みますか?"
                                            : "already exists. Import it as a copy?";
        case S::importAsCopy:     return jp ? "コピーとして読み込む" : "Import as copy";
        case S::cancel:           return jp ? "キャンセル" : "Cancel";
        case S::tunerFooterMuted: return jp ? "A440 - A1まで対応 - チューニング中は出力をミュートしています"
                                            : "A440 - range to A1 - output muted while tuning";
        case S::tunerFooterLive:  return jp ? "A440 - A1まで対応 - 出力はミュートされていません"
                                            : "A440 - range to A1 - output NOT muted";
        case S::metroAccentPrefix:return jp ? "小節の頭を強調: " : "Accent first beat: ";
        case S::modelMissingAmp:  return jp ? "警告: アンプモデルの読み込みに失敗しました — プラグインは無音です。"
                                            : "WARNING: amp model failed to load - plugin is silent.";
        case S::modelMissingBoost:return jp ? "警告: ブーストモデルの読み込みに失敗しました。"
                                            : "WARNING: boost model failed to load.";
        case S::modelMissingClean:return jp ? "警告: クリーンモデルの読み込みに失敗しました。"
                                            : "WARNING: clean model failed to load.";
        case S::aboutStory:       return jp ? "Chris Hale が、自分のアンプをキャプチャして作りました。"
                                            : "Built by Chris Hale, from captures of his own amps.";
        case S::aboutCredits:     return jp ? "JUCE と Neural Amp Modeler Core (MIT ライセンス) を使用しています。"
                                            : "Built with JUCE and the Neural Amp Modeler Core (MIT).";
        case S::aboutLatest:      return jp ? "最新バージョンを入手" : "Get the latest version";
        case S::aboutManual:      return jp ? "ユーザーマニュアル (PDF)" : "User Manual (PDF)";
        case S::aboutKofi:        return jp ? "Ko-fi で Kurisu を応援" : "Support Kurisu on Ko-fi";
        case S::aboutVersionPrefix:return jp ? "バージョン " : "Version ";
        case S::aboutMidiHeading:return jp ? "MIDI マップ" : "MIDI map";
        case S::delaySyncHost:    return jp ? "ホストのテンポに同期中" : "Synced to host tempo";
        case S::delaySyncMetro:   return jp ? "メトロノームのBPMに同期中" : "Synced to metronome BPM";
        case S::delayTapTooltip:  return jp ? "タップテンポ" : "Tap tempo";
        case S::calibrateButton:  return jp ? "調整" : "Calibrate";
        case S::metroTooltip:     return jp ? "メトロノーム" : "Metronome";
        case S::tunerButton:      return jp ? "チューナー" : "TUNER";
        case S::metroButton:      return jp ? "メトロノーム" : "METRONOME";
        case S::effectsButton:    return jp ? "エフェクト" : "EFFECTS";
        case S::monoButton:       return jp ? "モノ" : "MONO";
        case S::stereoButton:     return jp ? "ステレオ" : "STEREO";
        case S::closeButton:      return jp ? "閉じる" : "CLOSE";
        case S::aboutButton:      return jp ? "について" : "ABOUT";
        case S::deleteConfirmTitle:  return jp ? "プリセットを削除しますか？" : "Delete preset?";
        case S::deleteConfirmBody:   return jp ? " を削除します。よろしいですか？" : " will be deleted permanently.";
        case S::deleteConfirmButton: return jp ? "削除" : "Delete";
        case S::tunerMuteOn:     return jp ? "ミュート：オン" : "MUTE: ON";
        case S::tunerMuteOff:    return jp ? "ミュート：オフ" : "MUTE: OFF";
        case S::metroStart:      return jp ? "スタート" : "START";
        case S::metroStop:       return jp ? "ストップ" : "STOP";
        case S::skinHeading:     return jp ? "スキン" : "SKIN";
        case S::skinNameBlackout:return jp ? "ステルス・ブラックアウト" : "Stealth Blackout";
        case S::skinNameSeigaiha:return jp ? "青海波・あい" : "Seigaiha Indigo";
        case S::skinNameClassic: return jp ? "クラシック" : "Classic";
        case S::presetSectionFactory: return jp ? "ファクトリープリセット" : "Factory Presets";
        case S::presetSectionUser:    return jp ? "ユーザープリセット" : "User Presets";
        case S::updateAvailable:      return jp ? "新しいバージョン {v} が利用可能です" : "New version available: {v}";
        case S::updateUpToDate:       return jp ? "最新バージョンです。" : "You're up to date.";
        case S::numIds:           break;
    }
    return "";
}

// Convenience: the sentence for the processor's current language.
//
// Fix 27: the table above is UTF-8, but juce::String (const char*) decodes
// through CharPointer_ASCII — every byte above 127 became the codepoint of
// the same numeric value, so all Japanese rendered as Latin-1 mojibake on
// Chris's Mac. Decode explicitly as UTF-8 here, at the single point every
// localised string flows through.
inline juce::String L (StrId id, bool jp)
{
    return juce::String (juce::CharPointer_UTF8 (langStr (id, jp)));
}
