"""Paired Markdown sources and UI strings for the static Mathot portal."""

from __future__ import annotations

from typing import NamedTuple


class Page(NamedTuple):
    slug: str
    title: str
    source: str
    summary: str


# Keep stable public English URLs. A shared key maps language switches to the
# same topic, even where Turkish file names and source directories differ.
PAGES: dict[str, dict[str, Page]] = {
    "en": {
        "start": Page("getting-started", "Getting started", "docs/GETTING_STARTED.md",
                      "Set up your tools, build Studio and open a starter project."),
        "game": Page("first-2d-game", "Your first 2D game", "docs/FIRST_2D_GAME.md",
                     "Place sprites, add a scoring rule and package a game."),
        "studio": Page("studio", "Studio and Player", "apps/studio/README.md",
                       "Learn the shortcuts, debug scripts and import LDtk or Tiled maps."),
        "sdk": Page("c23-sdk-vscode", "C23 SDK and VS Code", "docs/C23_SDK_VSCODE.md",
                    "Build a gameplay module and reload it while you work."),
        "api": Page("api-guide", "C23 API guide", "docs/en/API.md",
                    "Link a CMake project and check version compatibility."),
        "architecture": Page("architecture", "Architecture", "docs/en/ARCHITECTURE.md",
                             "Follow a scene from Studio through the runtime to the screen."),
        "modules": Page("modules", "Module map", "docs/en/MODULES.md",
                        "Find the engine, tools and game systems in the source tree."),
        "colab": Page("colab", "Google Colab", "docs/en/COLAB.md",
                      "Run the CPU test profiles in an isolated Linux environment."),
        "goals": Page("future-goals", "Roadmap", "docs/ROADMAP.md",
                      "Explore the planned work for Mathot 2.1 and beyond."),
        "changes": Page("changelog", "Changelog", "docs/en/CHANGELOG.md",
                        "Review recent changes and migration notes."),
    },
    "tr": {
        "start": Page("baslangic", "Başlangıç", "docs/BASLANGIC.md",
                      "Araçları kurun, Studio’yu derleyin ve bir örnek proje açın."),
        "game": Page("ilk-2d-oyun", "İlk 2D oyununuz", "docs/ILK_2D_OYUN.md",
                     "Görselleri yerleştirin, puan kuralı ekleyin ve oyunu paketleyin."),
        "studio": Page("studyo", "Studio ve Player", "docs/STUDYO.md",
                       "Kısayolları öğrenin, betiğinizi inceleyin ve LDtk veya Tiled haritası ekleyin."),
        "sdk": Page("c23-sdk-vscode", "C23 SDK ve VS Code", "docs/C23_SDK_VSCODE_TR.md",
                    "Oyun modülünü derleyin ve çalışırken yeniden yükleyin."),
        "api": Page("api", "C23 API rehberi", "docs/API.md",
                    "Kitaplığı CMake ile bağlayın ve sürüm uyumluluğunu sınayın."),
        "architecture": Page("mimari", "Mimari", "docs/MIMARI.md",
                             "Sahnenin editörden ekrana nasıl ulaştığını inceleyin."),
        "modules": Page("moduller", "Modül haritası", "docs/MODUL_HARITASI.md",
                        "Motorda, araçlarda ve oyun sistemlerinde aradığınız dosyayı bulun."),
        "colab": Page("colab", "Google Colab", "docs/COLAB.md",
                      "İşlemci testlerini ayrı bir Linux ortamında çalıştırın."),
        "goals": Page("gelecek", "Yol haritası", "docs/GELECEK_HEDEFLERI.md",
                      "Mathot 2.1 ve sonrasında planlanan çalışmaları inceleyin."),
        "changes": Page("degisiklikler", "Değişiklik günlüğü", "CHANGELOG.md",
                        "Yenilikleri ve eski projeler için geçiş notlarını okuyun."),
    },
}

TEXT = {
    "en": {
        "home": "Home", "docs": "Documentation", "brand": "Mathot Docs",
        "lang": "Language", "menu": "Menu", "skip": "Skip to content",
        "search": "Search documentation", "empty": "No matching pages. Try a shorter search.",
        "results": "Search results", "copy": "Copy", "copied": "Copied",
        "fallback": "Text selected. Copy with your keyboard.", "onpage": "On this page",
        "guide": "Guides", "reference": "Reference", "resources": "Resources",
        "atlas": "Progress atlas (TR)", "api": "Doxygen API (TR)", "download": "Downloads",
        "headline": "Make your first 2D game",
        "intro": "Build a scene in Mathot Studio, give it rules and run it in the standalone Player. Start with a template or write your own C23 module.",
        "cta": "Get started", "alt": "Mathot Studio showing a scene, its object list and the inspector",
        "quick": "In the repository root", "prev": "Previous", "next": "Next",
        "view": "View source", "top": "Back to top", "other": "Türkçe",
    },
    "tr": {
        "home": "Ana sayfa", "docs": "Belgeler", "brand": "Mathot Belgeleri",
        "lang": "Dil", "menu": "Menü", "skip": "İçeriğe geç",
        "search": "Belgelerde ara", "empty": "Eşleşen sayfa bulunamadı. Daha kısa bir sözcük deneyin.",
        "results": "Arama sonuçları", "copy": "Kopyala", "copied": "Kopyalandı",
        "fallback": "Metin seçildi. Klavyenizden kopyalayın.", "onpage": "Bu sayfada",
        "guide": "Rehberler", "reference": "Başvuru", "resources": "Kaynaklar",
        "atlas": "İlerleme haritası", "api": "Doxygen API belgeleri", "download": "Sürümleri indir",
        "headline": "İlk 2D oyununuzu yapın",
        "intro": "Mathot Studio’da sahnenizi kurun, oyun kurallarını ekleyin ve oyunu bağımsız Player’da çalıştırın. Bir şablonla başlayabilir veya kendi C23 modülünüzü yazabilirsiniz.",
        "cta": "Başlayın", "alt": "Mathot Studio’da sahne, nesne listesi ve özellikler paneli",
        "quick": "Depo kökünde çalıştırın", "prev": "Önceki", "next": "Sonraki",
        "view": "Kaynağı görüntüle", "top": "Başa dön", "other": "English",
    },
}
