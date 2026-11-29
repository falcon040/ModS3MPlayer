> Historical reference only: StereoWidener was removed in the DSP suite update. See DSP_SUITE_UPDATE.md.

# StereoWidener – Audio Engine Infos (28.11.2026)

Basis: ModS3MPlayer_VS2022_StereoWidener_Menu_Order.zip.

Rechtsklick auf i: neue Rubrik STEREOWIDENER | 0.0.2 ADAPTATION in der rechten Spalte. Anzeige der eingestellten Stärke, Bypass bei 0 % oder 100 % Mono, sonst konfigurierter Zustand (Wiedergabe/Pause/Leerlauf/Wechsel bzw. geschlossenes Gerät), DSP-Ausgaberate nach FIR, Float32-I/O/Float64-DSP, Velvet Noise 14 Taps und 8 Allpass-Biquads je Kanal, 180-Hz-Butterworth-Hochpass zweiter Ordnung nur im zusätzlichen Seitensignal, adaptive Transientenabschwächung (Attack 1 ms/Release 70 ms), Stärkeglättung 20 ms, Headroom-Schutz und Erhalt der Mono-Summe vor Endbegrenzung bis auf Float32-Rundung.

Die Anzeige meldet die Einstellung, nicht die momentane Aktivität der Audio-Hardware. Bereits übergebene WaveOut-Blöcke können noch mit der alten Einstellung laufen. Der vorhandene UI-Timer aktualisiert das Modell; keine neuen Timer, Threads oder Audioabfragen. Die vorhandene automatische Vermessung und Monitoranpassung des Infofensters bleiben erhalten. Hauptfenster, Menüanordnung, DSP, Decoder und Compileroptionen unverändert.

Geänderte Dateien: src/main.cpp (Übergabe des eingestellten Widener-Werts), src/audio_info_model.h (Rubrik), tests/audio_info_model_regression.cpp und Testprotokoll. Portable Tests unter GCC C++17: 2.880 neue Modellkombinationen, 192 bisherige Codec-/Audioeinstellungen und 36 SidplayFP-Chipkonfigurationen erfolgreich. Keine neuen Audiotests und kein nativer Windows-Build; tatsächliche GDI+-Darstellung nicht geprüft.
