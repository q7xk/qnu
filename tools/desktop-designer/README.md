# QNU Desktop Designer

QNU'yu açmadan / boot etmeden masaüstünü bu makinede tasarla ve gerçek QNU kaynaklarına yaz.

## Başlatma

```bash
cd /home/q7xk/Projeler/qnu
node tools/desktop-designer/server.js
# tarayıcıda: http://127.0.0.1:4173
```

Hangi dizinde olursan ol çalıştırmak istersen:

```bash
~/.local/bin/qnu-designer
```

Sunucu bağımlılık gerektirmez (yalnızca Node.js). `index.html` tek başına açılırsa canlı önizleme ve C token çıktısı çalışır; kaynak dosya düzenleme ve "QNU'ya uygula" için sunucu gerekir.

## Özellikler

- Canlı masaüstü önizlemesi: renk paleti, panel yüksekliği, köşe yarıçapı, marka/sürüm metni, karşılama başlığı ve 4 kart.
- **QNU'ya uygula**: seçilen değerleri `kernel/gui/gui.c` içindeki `C_*` renk sabitlerine, `PANEL_H` değerine, karşılama başlığına ve kart başlık/açıklamalarına yazar.
- **Kaynak dosyalar**: `kernel/gui/*.c` ve `kernel/include/qnu/gui_*.h` dosyalarını doğrudan tarayıcıda aç/düzenle/kaydet (Ctrl+S). Yol izin listesi sunucuda sabittir.

Bu araç tamamen QNU dışında (host tarafında) çalışır; QNU açılmaz.
