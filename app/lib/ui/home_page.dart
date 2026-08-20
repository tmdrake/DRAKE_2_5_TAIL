import 'dart:math' as math;

import 'package:flutter/material.dart';

import '../ble/nus_constants.dart';
import '../ble/tail_link.dart';
import '../ble/tail_state.dart';
import 'gpu_ambient_bg.dart';

class HomePage extends StatefulWidget {
  const HomePage({super.key, required this.link});
  final TailLink link;

  @override
  State<HomePage> createState() => _HomePageState();
}

class _HomePageState extends State<HomePage> with WidgetsBindingObserver {
  TailLink get link => widget.link;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
    link.addListener(_on);
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    link.removeListener(_on);
    super.dispose();
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.resumed) {
      link.onAppResumed();
    }
  }

  void _on() {
    if (mounted) setState(() {});
  }

  Color _linkColor(ColorScheme cs) {
    switch (link.linkState) {
      case LinkState.linked:
        return Colors.lightGreenAccent;
      case LinkState.stale:
        return Colors.orangeAccent;
      case LinkState.scanning:
      case LinkState.connecting:
      case LinkState.retrying:
        return cs.secondary;
      case LinkState.off:
        return cs.onSurface.withValues(alpha: 0.65);
    }
  }

  bool get _canCmd => link.isLinked;

  Widget _headCircle({double size = 36}) {
    return Container(
      width: size,
      height: size,
      decoration: BoxDecoration(
        shape: BoxShape.circle,
        border: Border.all(
          color: const Color(0xFF9D4EDD).withValues(alpha: 0.7),
          width: 1.5,
        ),
        boxShadow: [
          BoxShadow(
            color: const Color(0xFF9D4EDD).withValues(alpha: 0.25),
            blurRadius: 6,
          ),
        ],
      ),
      child: ClipOval(
        child: Image.asset(
          'assets/tmdrake_head.png',
          width: size,
          height: size,
          fit: BoxFit.cover,
          errorBuilder: (_, _, _) => Container(
            color: const Color(0xFF1A0B2E),
            alignment: Alignment.center,
            child: Icon(
              Icons.pets,
              size: size * 0.55,
              color: const Color(0xFF9D4EDD),
            ),
          ),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final cs = Theme.of(context).colorScheme;
    final s = link.suit;
    final accent = _linkColor(cs);

    return Scaffold(
      backgroundColor: Colors.transparent,
      appBar: AppBar(
        title: Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            _headCircle(size: 36),
            const SizedBox(width: 10),
            const Text(
              'Drake 2.5',
              style: TextStyle(fontWeight: FontWeight.bold),
            ),
          ],
        ),
        centerTitle: true,
        backgroundColor: Colors.transparent,
        surfaceTintColor: Colors.transparent,
        elevation: 0,
        actions: [
          if (link.isLinked ||
              link.linkState == LinkState.retrying ||
              link.linkState == LinkState.connecting)
            IconButton(
              tooltip: 'Stop link',
              onPressed: () => link.disconnect(userInitiated: true),
              icon: const Icon(Icons.link_off),
            ),
        ],
      ),
      body: GpuAmbientBg(
        linkState: link.linkState,
        accent: accent,
        child: SafeArea(
          child: ListView(
            padding: const EdgeInsets.fromLTRB(16, 4, 16, 28),
            children: [
              _statusChip(cs, accent),
              const SizedBox(height: 12),
              if (link.isLinked)
                _controls(cs, s)
              else
                _scanBlock(cs),
              const SizedBox(height: 16),
              _keepLinkedTile(cs),
            ],
          ),
        ),
      ),
    );
  }

  Widget _statusChip(ColorScheme cs, Color accent) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
      decoration: BoxDecoration(
        color: accent.withValues(alpha: 0.12),
        borderRadius: BorderRadius.circular(12),
        border: Border.all(color: accent.withValues(alpha: 0.4)),
      ),
      child: Row(
        children: [
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(20),
              border: Border.all(color: accent),
            ),
            child: Text(
              link.linkState.label,
              style: TextStyle(
                fontSize: 11,
                fontWeight: FontWeight.w800,
                letterSpacing: 0.6,
                color: accent,
              ),
            ),
          ),
          const SizedBox(width: 10),
          Expanded(
            child: Text(
              link.statusMsg,
              style: TextStyle(color: accent, fontWeight: FontWeight.w500),
            ),
          ),
        ],
      ),
    );
  }

  Widget _keepLinkedTile(ColorScheme cs) {
    return Column(
      children: [
        SwitchListTile(
          contentPadding: EdgeInsets.zero,
          title: const Text('Keep tail linked'),
          subtitle: Text(
            link.savedName == null
                ? 'After first connect, auto-reconnect this tail'
                : 'Saved ${link.savedName}',
            style: const TextStyle(fontSize: 12, color: Colors.white54),
          ),
          value: link.keepLinked,
          onChanged: link.setKeepLinked,
        ),
        if (link.savedRemoteId != null)
          Align(
            alignment: Alignment.centerLeft,
            child: TextButton.icon(
              onPressed: link.forgetSaved,
              icon: const Icon(Icons.link_off, size: 18),
              label: const Text('Forget saved tail'),
            ),
          ),
      ],
    );
  }

  Widget _scanBlock(ColorScheme cs) {
    final busy = link.linkState == LinkState.scanning ||
        link.linkState == LinkState.connecting ||
        link.linkState == LinkState.retrying;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (busy)
          Container(
            padding: const EdgeInsets.symmetric(vertical: 14, horizontal: 12),
            decoration: BoxDecoration(
              color: cs.secondary.withValues(alpha: 0.12),
              borderRadius: BorderRadius.circular(10),
              border: Border.all(color: cs.secondary.withValues(alpha: 0.35)),
            ),
            child: Row(
              mainAxisAlignment: MainAxisAlignment.center,
              children: [
                SizedBox(
                  width: 18,
                  height: 18,
                  child: CircularProgressIndicator(
                    strokeWidth: 2,
                    color: cs.secondary,
                  ),
                ),
                const SizedBox(width: 10),
                Flexible(
                  child: Text(
                    link.linkState == LinkState.retrying
                        ? 'Auto-reconnecting…'
                        : link.linkState == LinkState.connecting
                            ? 'Connecting…'
                            : 'Scanning…',
                    style: TextStyle(
                      fontWeight: FontWeight.w600,
                      color: cs.secondary,
                    ),
                  ),
                ),
              ],
            ),
          )
        else if (link.keepLinked && link.savedRemoteId != null)
          Container(
            padding: const EdgeInsets.symmetric(vertical: 14, horizontal: 12),
            decoration: BoxDecoration(
              color: Colors.white.withValues(alpha: 0.05),
              borderRadius: BorderRadius.circular(10),
            ),
            child: Text(
              'Keep linked — waiting for ${link.savedName ?? 'tail'}…',
              textAlign: TextAlign.center,
              style: TextStyle(
                color: cs.onSurface.withValues(alpha: 0.75),
              ),
            ),
          )
        else
          SizedBox(
            height: 48,
            child: FilledButton.icon(
              onPressed: link.startScan,
              icon: const Icon(Icons.bluetooth_searching),
              label: const Text('Scan for tails'),
            ),
          ),
        const SizedBox(height: 8),
        Text(
          'First setup: scan and tap TMDrake_2.5. After that the app remembers it and reconnects.',
          style: TextStyle(
            color: cs.onSurface.withValues(alpha: 0.6),
            fontSize: 12,
          ),
        ),
        const SizedBox(height: 12),
        if (!busy)
          TextButton(
            onPressed: link.startScan,
            child: const Text('Scan for a different tail'),
          ),
        ...link.found.map((f) {
          final prefer = f.name == targetDeviceName;
          return Card(
            color: prefer
                ? cs.primary.withValues(alpha: 0.25)
                : const Color(0xCC1E1230),
            child: ListTile(
              leading: _headCircle(size: 36),
              title: Text(f.name),
              subtitle: Text('${f.device.remoteId.str}  ·  ${f.rssi} dBm'),
              trailing: const Icon(Icons.chevron_right),
              onTap: () => link.connect(f.device),
            ),
          );
        }),
      ],
    );
  }

  Widget _controls(ColorScheme cs, TailState s) {
    return AbsorbPointer(
      absorbing: !_canCmd,
      child: Opacity(
        opacity: _canCmd ? 1 : 0.45,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            if (s.uptimeSec > 0)
              Padding(
                padding: const EdgeInsets.only(bottom: 10),
                child: Text(
                  'U ${s.uptimeSec}s  ·  Seq ${s.hbSeq}  ·  Mic ${s.micLevel}',
                  style: TextStyle(color: cs.onSurface.withValues(alpha: 0.7)),
                ),
              ),
            const Text(
              'Modes',
              style: TextStyle(fontSize: 16, fontWeight: FontWeight.bold),
            ),
            const SizedBox(height: 8),
            LayoutBuilder(
              builder: (context, c) {
                const cols = 3;
                const gap = 8.0;
                final w = ((c.maxWidth - gap * (cols - 1)) / cols).clamp(
                  0.0,
                  c.maxWidth,
                );
                Widget tile({
                  required bool sel,
                  required IconData icon,
                  required String name,
                  required VoidCallback onTap,
                }) {
                  return SizedBox(
                    width: w,
                    child: Material(
                      color: sel
                          ? cs.primary.withValues(alpha: 0.45)
                          : const Color(0xCC1E1230),
                      borderRadius: BorderRadius.circular(14),
                      child: InkWell(
                        borderRadius: BorderRadius.circular(14),
                        onTap: onTap,
                        child: Padding(
                          padding: const EdgeInsets.symmetric(vertical: 12),
                          child: Column(
                            children: [
                              Icon(
                                icon,
                                color: sel
                                    ? cs.secondary
                                    : cs.onSurface.withValues(alpha: 0.75),
                              ),
                              const SizedBox(height: 4),
                              Text(
                                name,
                                textAlign: TextAlign.center,
                                maxLines: 1,
                                overflow: TextOverflow.ellipsis,
                                style: TextStyle(
                                  fontSize: 11,
                                  fontWeight:
                                      sel ? FontWeight.w700 : FontWeight.w500,
                                ),
                              ),
                            ],
                          ),
                        ),
                      ),
                    ),
                  );
                }

                final tiles = <Widget>[];
                for (final m in kModes) {
                  tiles.add(
                    tile(
                      sel: !s.eqOn &&
                          !s.policeOn &&
                          !s.beatOn &&
                          s.mode == m['id'],
                      icon: m['icon'] as IconData,
                      name: m['name'] as String,
                      onTap: () => link.setMode(m['id'] as int),
                    ),
                  );
                  if (m['id'] == 2) {
                    tiles.add(
                      tile(
                        sel: s.eqOn,
                        icon: Icons.ssid_chart,
                        name: 'Equalizer',
                        onTap: link.setEqualizer,
                      ),
                    );
                  }
                  if (m['id'] == 10) {
                    tiles.add(
                      tile(
                        sel: s.policeOn,
                        icon: Icons.local_police,
                        name: 'Police',
                        onTap: link.setPolice,
                      ),
                    );
                    tiles.add(
                      tile(
                        sel: s.beatOn,
                        icon: Icons.music_note,
                        name: 'Beat',
                        onTap: link.setBeat,
                      ),
                    );
                  }
                }
                return Wrap(
                  spacing: gap,
                  runSpacing: gap,
                  children: tiles,
                );
              },
            ),
            const SizedBox(height: 18),
            const Text(
              'Theme',
              style: TextStyle(fontSize: 16, fontWeight: FontWeight.bold),
            ),
            const SizedBox(height: 8),
            Wrap(
              spacing: 10,
              children: [
                ...kThemes.map((t) {
                  final sel = s.activeTheme == t['key'];
                  return GestureDetector(
                    onTap: () => link.applyTheme(t),
                    child: Container(
                      width: 48,
                      height: 48,
                      decoration: BoxDecoration(
                        color: t['color'] as Color,
                        shape: BoxShape.circle,
                        border: Border.all(
                          color: sel ? Colors.white : Colors.white24,
                          width: sel ? 3 : 1.5,
                        ),
                      ),
                      child: sel
                          ? const Icon(Icons.check, color: Colors.white, size: 22)
                          : null,
                    ),
                  );
                }),
                GestureDetector(
                  onTap: _openColor,
                  child: Container(
                    width: 48,
                    height: 48,
                    decoration: BoxDecoration(
                      shape: BoxShape.circle,
                      gradient: const SweepGradient(
                        colors: [
                          Colors.red,
                          Colors.yellow,
                          Colors.green,
                          Colors.cyan,
                          Colors.blue,
                          Colors.purple,
                          Colors.red,
                        ],
                      ),
                      border: Border.all(
                        color: s.activeTheme == 'custom'
                            ? Colors.white
                            : Colors.white24,
                        width: s.activeTheme == 'custom' ? 3 : 1.5,
                      ),
                    ),
                    child: const Icon(Icons.colorize, color: Colors.white, size: 20),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 16),
            _slider('Brightness', s.brightness, 0, 100, Icons.brightness_6, (v) {
              setState(() => s.brightness = v);
              link.sendDebounced('B${v.round()}');
            }),
            _slider('Speed', s.speed, 0, 100, Icons.speed, (v) {
              setState(() => s.speed = v);
              link.sendDebounced('V${v.round()}');
            }),
            const SizedBox(height: 6),
            const Text(
              'Spectrum · tap a band to trigger LEDs',
              style: TextStyle(fontSize: 16, fontWeight: FontWeight.bold),
            ),
            const SizedBox(height: 8),
            _spectrum(cs, s),
            const SizedBox(height: 6),
            Text(
              'K${s.triggerBand}  ~${kBandHz[s.triggerBand.clamp(0, 15)]} Hz'
              '  ·  G wakes  ·  inject ${kInjectSrc[s.injectSrc.clamp(0, 2)]}',
              style: const TextStyle(fontSize: 12, color: Colors.white54),
            ),
            const SizedBox(height: 8),
            _triSelect(
              cs: cs,
              title: 'Phase / Pulse audio (after gate)',
              value: s.injectSrc.clamp(0, 2),
              labels: kInjectSrc,
              captions: kInjectHint,
              onChanged: link.setInjectSrc,
            ),
            const SizedBox(height: 16),
            const Text(
              'Mic',
              style: TextStyle(fontSize: 16, fontWeight: FontWeight.bold),
            ),
            const SizedBox(height: 4),
            Text(
              s.bpm > 0
                  ? 'BPM ${s.bpm}  ·  conf ${s.bpmConf}%'
                  : 'BPM —  ·  listening (kick flux K0–K2)',
              style: TextStyle(
                fontSize: 15,
                fontWeight: FontWeight.w700,
                color: s.bpm > 0 ? cs.secondary : Colors.white54,
              ),
            ),
            const SizedBox(height: 8),
            _bpmHist(cs, s),
            const SizedBox(height: 4),
            const Text(
              '70–180 · 5 BPM/bar · peak-norm IOI (same hist as Conf)',
              style: TextStyle(fontSize: 12, color: Colors.white54),
            ),
            const SizedBox(height: 8),
            SizedBox(
              width: double.infinity,
              child: FilledButton.tonalIcon(
                onPressed: link.toggleBeat,
                icon: Icon(s.beatOn ? Icons.music_note : Icons.music_off),
                label: Text(
                  s.beatOn
                      ? (s.bpm > 0
                          ? 'Beat drive ON  ·  ${s.bpm} BPM'
                          : 'Beat drive ON  ·  waiting for lock')
                      : 'Drive LEDs from BPM',
                ),
              ),
            ),
            const SizedBox(height: 8),
            _micVsGate(cs, s),
            const SizedBox(height: 4),
            Text(
              'Same number: STAT Mic (EMA) vs G. Wake when Mic > G and detect is on. '
              'VU/inject use a separate 0–1 excess, not this bar.',
              style: const TextStyle(fontSize: 12, color: Colors.white54),
            ),
            Text(
              '${kGainDb[s.gainMode.clamp(0, 2)]}  ·  AR ${kArRatio[s.arMode.clamp(0, 2)]}',
              style: const TextStyle(fontSize: 12, color: Colors.white38),
            ),
            SwitchListTile(
              contentPadding: EdgeInsets.zero,
              title: const Text('Sound detect'),
              value: s.soundOn,
              onChanged: (v) {
                setState(() => s.soundOn = v);
                link.send(v ? 'E' : 'e');
              },
            ),
            _slider('Amp % (S)', s.amp, 10, 400, Icons.mic, (v) {
              setState(() => s.amp = v);
              link.sendDebounced('S${v.round()}');
            }),
            _slider('Gate (G)', s.gate, 5, 2000, Icons.door_front_door, (v) {
              setState(() => s.gate = v);
              link.sendDebounced('G${v.round()}');
            }),
            const SizedBox(height: 8),
            _triSelect(
              cs: cs,
              title: 'MAX9814 gain (GPIO 32)',
              value: s.gainMode.clamp(0, 2),
              labels: kGainDb,
              captions: kGainHint,
              onChanged: link.setGainMode,
            ),
            _triSelect(
              cs: cs,
              title: 'Attack / release (GPIO 33)',
              value: s.arMode.clamp(0, 2),
              labels: kArRatio,
              captions: kArHint,
              onChanged: link.setArMode,
            ),
            const SizedBox(height: 8),
            SizedBox(
              width: double.infinity,
              child: FilledButton.tonalIcon(
                onPressed: () => link.send('L'),
                icon: const Icon(Icons.flash_on),
                label: const Text('Flash'),
              ),
            ),
            const SizedBox(height: 16),
            Text(
              'v$appVersionLabel  ·  TMDrake  ·  tail only',
              style: const TextStyle(fontSize: 11, color: Colors.white38),
            ),
          ],
        ),
      ),
    );
  }

  Widget _spectrum(ColorScheme cs, TailState s) {
    return SizedBox(
      height: 132,
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: List.generate(16, (i) {
          final v = (i < s.spec.length ? s.spec[i] : 0) / 255.0;
          final sel = s.triggerBand == i;
          return Expanded(
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: 1.5),
              child: GestureDetector(
                onTap: () => link.setTriggerBand(i),
                child: Column(
                  children: [
                    Expanded(
                      child: Align(
                        alignment: Alignment.bottomCenter,
                        child: FractionallySizedBox(
                          heightFactor: v.clamp(0.04, 1.0),
                          widthFactor: 1,
                          child: DecoratedBox(
                            decoration: BoxDecoration(
                              color: sel
                                  ? const Color(0xFFFFB428)
                                  : cs.secondary.withValues(alpha: 0.35 + 0.65 * v),
                              borderRadius: BorderRadius.circular(3),
                              border: sel
                                  ? Border.all(color: Colors.white, width: 1.2)
                                  : null,
                            ),
                          ),
                        ),
                      ),
                    ),
                    const SizedBox(height: 4),
                    Text(
                      kBandHz[i] >= 1000
                          ? '${(kBandHz[i] / 1000).toStringAsFixed(kBandHz[i] % 1000 == 0 ? 0 : 1)}k'
                          : '${kBandHz[i]}',
                      style: TextStyle(
                        fontSize: 8,
                        color: sel ? Colors.white : Colors.white54,
                        fontWeight: sel ? FontWeight.w700 : FontWeight.w400,
                      ),
                    ),
                  ],
                ),
              ),
            ),
          );
        }),
      ),
    );
  }

  Widget _bpmHist(ColorScheme cs, TailState s) {
    return SizedBox(
      height: 96,
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: List.generate(kBhistBars, (i) {
          final v = (i < s.bhist.length ? s.bhist[i] : 0) / 255.0;
          final lo = bhistBarLo(i);
          final hi = bhistBarHi(i);
          final sel = s.bpm > 0 && s.bpm >= lo && s.bpm <= hi;
          final label = i == kBhistBars - 1
              ? '$kBhistHi'
              : (i % 4 == 0 ? '$lo' : '');
          return Expanded(
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: 1),
              child: Column(
                children: [
                  Expanded(
                    child: Align(
                      alignment: Alignment.bottomCenter,
                      child: FractionallySizedBox(
                        heightFactor: v.clamp(0.04, 1.0),
                        widthFactor: 1,
                        child: DecoratedBox(
                          decoration: BoxDecoration(
                            color: sel
                                ? const Color(0xFFFFB428)
                                : const Color(0xFF9D4EDD)
                                    .withValues(alpha: 0.35 + 0.65 * v),
                            borderRadius: BorderRadius.circular(2),
                            border: sel
                                ? Border.all(color: Colors.white, width: 1.1)
                                : null,
                          ),
                        ),
                      ),
                    ),
                  ),
                  const SizedBox(height: 3),
                  Text(
                    label,
                    style: TextStyle(
                      fontSize: 8,
                      color: sel ? Colors.white : Colors.white54,
                      fontWeight: sel ? FontWeight.w700 : FontWeight.w400,
                    ),
                  ),
                ],
              ),
            ),
          );
        }),
      ),
    );
  }

  Widget _micVsGate(ColorScheme cs, TailState s) {
    final scale = [
      400.0,
      s.gate * 2.0,
      s.micLevel.toDouble() * 1.15,
    ].reduce((a, b) => a > b ? a : b);
    final micT = (s.micLevel / scale).clamp(0.0, 1.0);
    final gateT = (s.gate / scale).clamp(0.0, 1.0);
    final hot = s.soundOn && s.micLevel > s.gate;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SizedBox(
          height: 18,
          child: LayoutBuilder(
            builder: (context, box) {
              return Stack(
                children: [
                  Container(
                    decoration: BoxDecoration(
                      color: Colors.white12,
                      borderRadius: BorderRadius.circular(6),
                    ),
                  ),
                  FractionallySizedBox(
                    widthFactor: micT,
                    child: Container(
                      decoration: BoxDecoration(
                        color: hot ? const Color(0xFF3DDC84) : cs.secondary,
                        borderRadius: BorderRadius.circular(6),
                      ),
                    ),
                  ),
                  Positioned(
                    left: (gateT * box.maxWidth - 1).clamp(0.0, box.maxWidth - 2),
                    top: 0,
                    bottom: 0,
                    child: Container(width: 2, color: Colors.white),
                  ),
                ],
              );
            },
          ),
        ),
        const SizedBox(height: 4),
        Text(
          hot
              ? 'Mic ${s.micLevel}  >  G ${s.gate.round()}   wake'
              : 'Mic ${s.micLevel}  ≤  G ${s.gate.round()}   idle',
          style: TextStyle(
            fontSize: 13,
            fontWeight: FontWeight.w600,
            color: hot ? const Color(0xFF3DDC84) : Colors.white70,
          ),
        ),
      ],
    );
  }

  Widget _triSelect({
    required ColorScheme cs,
    required String title,
    required int value,
    required List<String> labels,
    required List<String> captions,
    required ValueChanged<int> onChanged,
  }) {
    return Padding(
      padding: const EdgeInsets.only(bottom: 10),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(title, style: const TextStyle(fontWeight: FontWeight.w600)),
          const SizedBox(height: 6),
          Row(
            children: List.generate(3, (i) {
              final sel = value == i;
              return Expanded(
                child: Padding(
                  padding: EdgeInsets.only(left: i == 0 ? 0 : 6),
                  child: Material(
                    color: sel
                        ? cs.primary.withValues(alpha: 0.45)
                        : const Color(0xCC1E1230),
                    borderRadius: BorderRadius.circular(10),
                    child: InkWell(
                      borderRadius: BorderRadius.circular(10),
                      onTap: () => onChanged(i),
                      child: Padding(
                        padding: const EdgeInsets.symmetric(vertical: 10),
                        child: Column(
                          children: [
                            Text(
                              labels[i],
                              textAlign: TextAlign.center,
                              style: TextStyle(
                                fontSize: 13,
                                fontWeight:
                                    sel ? FontWeight.w700 : FontWeight.w500,
                              ),
                            ),
                            const SizedBox(height: 2),
                            Text(
                              captions[i],
                              style: const TextStyle(
                                fontSize: 10,
                                color: Colors.white54,
                              ),
                            ),
                          ],
                        ),
                      ),
                    ),
                  ),
                ),
              );
            }),
          ),
        ],
      ),
    );
  }

  Widget _slider(
    String label,
    double value,
    double min,
    double max,
    IconData icon,
    ValueChanged<double> onChanged,
  ) {
    return Column(
      children: [
        Row(
          children: [
            Icon(icon, size: 18, color: const Color(0xFF00D4FF)),
            const SizedBox(width: 6),
            Text(label),
            const Spacer(),
            Text(
              value.round().toString(),
              style: const TextStyle(fontWeight: FontWeight.w600),
            ),
          ],
        ),
        Slider(
          value: value.clamp(min, max),
          min: min,
          max: max,
          onChanged: onChanged,
        ),
      ],
    );
  }

  Future<void> _openColor() async {
    var hsv = HSVColor.fromColor(link.suit.baseColor).withValue(1);
    await showModalBottomSheet<void>(
      context: context,
      isScrollControlled: true,
      backgroundColor: const Color(0xFF1A0B2E),
      shape: const RoundedRectangleBorder(
        borderRadius: BorderRadius.vertical(top: Radius.circular(20)),
      ),
      builder: (ctx) {
        return StatefulBuilder(
          builder: (ctx, setS) {
            final c = hsv.toColor();
            final r = (c.r * 255).round();
            final g = (c.g * 255).round();
            final b = (c.b * 255).round();
            void apply(HSVColor next) {
              setS(() => hsv = next.withValue(1));
              link.applyCustomColor(next.withValue(1).toColor());
            }

            return SafeArea(
              child: Padding(
                padding: const EdgeInsets.fromLTRB(16, 10, 16, 20),
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Center(
                      child: Container(
                        width: 40,
                        height: 4,
                        margin: const EdgeInsets.only(bottom: 14),
                        decoration: BoxDecoration(
                          color: Colors.white24,
                          borderRadius: BorderRadius.circular(2),
                        ),
                      ),
                    ),
                    const Text(
                      'Custom color',
                      style: TextStyle(
                        fontSize: 16,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 4),
                    Text(
                      'RGB  $r, $g, $b  ·  drag the wheel',
                      style: const TextStyle(
                        fontSize: 13,
                        color: Colors.white70,
                        fontFeatures: [FontFeature.tabularFigures()],
                      ),
                    ),
                    const SizedBox(height: 16),
                    _HueWheel(hsv: hsv, onChanged: apply),
                    const SizedBox(height: 16),
                    Wrap(
                      alignment: WrapAlignment.center,
                      spacing: 10,
                      runSpacing: 10,
                      children: _kQuickColors.map((qc) {
                        final sel = (r - qc.r * 255).abs() < 8 &&
                            (g - qc.g * 255).abs() < 8 &&
                            (b - qc.b * 255).abs() < 8;
                        return GestureDetector(
                          onTap: () => apply(HSVColor.fromColor(qc)),
                          child: Container(
                            width: 36,
                            height: 36,
                            decoration: BoxDecoration(
                              color: qc,
                              shape: BoxShape.circle,
                              border: Border.all(
                                color: sel ? Colors.white : Colors.white24,
                                width: sel ? 3 : 1.5,
                              ),
                            ),
                          ),
                        );
                      }).toList(),
                    ),
                    const SizedBox(height: 16),
                    SizedBox(
                      width: double.infinity,
                      child: FilledButton(
                        onPressed: () => Navigator.pop(ctx),
                        child: const Text('Done'),
                      ),
                    ),
                  ],
                ),
              ),
            );
          },
        );
      },
    );
  }
}

const List<Color> _kQuickColors = [
  Color.fromRGBO(255, 40, 80, 1),
  Color.fromRGBO(255, 120, 0, 1),
  Color.fromRGBO(255, 220, 40, 1),
  Color.fromRGBO(40, 220, 80, 1),
  Color.fromRGBO(0, 220, 220, 1),
  Color.fromRGBO(40, 120, 255, 1),
  Color.fromRGBO(180, 60, 255, 1),
  Color.fromRGBO(255, 255, 255, 1),
];

class _HueWheel extends StatelessWidget {
  const _HueWheel({required this.hsv, required this.onChanged});

  final HSVColor hsv;
  final ValueChanged<HSVColor> onChanged;

  static const double _size = 236;

  HSVColor _at(Offset local) {
    final c = _size / 2;
    final dx = local.dx - c;
    final dy = local.dy - c;
    final dist = math.sqrt(dx * dx + dy * dy);
    final maxR = c - 8;
    final sat = (dist / maxR).clamp(0.0, 1.0);
    var deg = math.atan2(dy, dx) * 180 / math.pi;
    if (deg < 0) deg += 360;
    return HSVColor.fromAHSV(1, deg, sat, 1);
  }

  @override
  Widget build(BuildContext context) {
    final angle = hsv.hue * math.pi / 180;
    final r = hsv.saturation.clamp(0.0, 1.0) * (_size / 2 - 8);
    final thumb = Offset(_size / 2 + math.cos(angle) * r,
        _size / 2 + math.sin(angle) * r);

    return Center(
      child: GestureDetector(
        onTapDown: (e) => onChanged(_at(e.localPosition)),
        onPanUpdate: (e) => onChanged(_at(e.localPosition)),
        child: SizedBox(
          width: _size,
          height: _size,
          child: Stack(
            children: [
              const CustomPaint(size: Size.square(_size), painter: _WheelPaint()),
              Positioned(
                left: thumb.dx - 11,
                top: thumb.dy - 11,
                child: Container(
                  width: 22,
                  height: 22,
                  decoration: BoxDecoration(
                    shape: BoxShape.circle,
                    color: hsv.toColor(),
                    border: Border.all(color: Colors.white, width: 3),
                    boxShadow: const [
                      BoxShadow(color: Colors.black54, blurRadius: 4),
                    ],
                  ),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _WheelPaint extends CustomPainter {
  const _WheelPaint();

  @override
  void paint(Canvas canvas, Size size) {
    final c = Offset(size.width / 2, size.height / 2);
    final radius = size.width / 2 - 4;
    final rect = Rect.fromCircle(center: c, radius: radius);
    final hue = Paint()
      ..shader = const SweepGradient(
        colors: [
          Color(0xFFFF0000),
          Color(0xFFFFFF00),
          Color(0xFF00FF00),
          Color(0xFF00FFFF),
          Color(0xFF0000FF),
          Color(0xFFFF00FF),
          Color(0xFFFF0000),
        ],
      ).createShader(rect);
    canvas.drawCircle(c, radius, hue);
    final fade = Paint()
      ..shader = RadialGradient(
        colors: [Colors.white, Colors.white.withValues(alpha: 0)],
      ).createShader(rect);
    canvas.drawCircle(c, radius, fade);
  }

  @override
  bool shouldRepaint(covariant CustomPainter oldDelegate) => false;
}
