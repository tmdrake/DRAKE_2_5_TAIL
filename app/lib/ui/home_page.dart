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
                return Wrap(
                  spacing: gap,
                  runSpacing: gap,
                  children: kModes.map((m) {
                    final sel = s.mode == m['id'];
                    return SizedBox(
                      width: w,
                      child: Material(
                        color: sel
                            ? cs.primary.withValues(alpha: 0.45)
                            : const Color(0xCC1E1230),
                        borderRadius: BorderRadius.circular(14),
                        child: InkWell(
                          borderRadius: BorderRadius.circular(14),
                          onTap: () => link.setMode(m['id'] as int),
                          child: Padding(
                            padding: const EdgeInsets.symmetric(vertical: 12),
                            child: Column(
                              children: [
                                Icon(
                                  m['icon'] as IconData,
                                  color: sel
                                      ? cs.secondary
                                      : cs.onSurface.withValues(alpha: 0.75),
                                ),
                                const SizedBox(height: 4),
                                Text(
                                  m['name'] as String,
                                  textAlign: TextAlign.center,
                                  maxLines: 1,
                                  overflow: TextOverflow.ellipsis,
                                  style: TextStyle(
                                    fontSize: 11,
                                    fontWeight: sel
                                        ? FontWeight.w700
                                        : FontWeight.w500,
                                  ),
                                ),
                              ],
                            ),
                          ),
                        ),
                      ),
                    );
                  }).toList(),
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
              'Trigger K${s.triggerBand}  ~${kBandHz[s.triggerBand.clamp(0, 15)]} Hz',
              style: const TextStyle(fontSize: 12, color: Colors.white54),
            ),
            const SizedBox(height: 16),
            const Text(
              'Mic',
              style: TextStyle(fontSize: 16, fontWeight: FontWeight.bold),
            ),
            const SizedBox(height: 8),
            ClipRRect(
              borderRadius: BorderRadius.circular(6),
              child: LinearProgressIndicator(
                value: (s.micLevel / 800).clamp(0.0, 1.0),
                minHeight: 12,
                backgroundColor: Colors.white12,
                color: cs.secondary,
              ),
            ),
            const SizedBox(height: 4),
            Text(
              'raw Mic ${s.micLevel}  ·  gate ${s.gate.round()}',
              style: const TextStyle(fontSize: 12, color: Colors.white54),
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
            Row(
              children: [
                Expanded(
                  child: FilledButton.tonalIcon(
                    onPressed: () => link.send('L'),
                    icon: const Icon(Icons.flash_on),
                    label: const Text('Flash'),
                  ),
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: FilledButton.tonalIcon(
                    onPressed: () => link.send('R'),
                    icon: const Icon(Icons.refresh),
                    label: const Text('Resync'),
                  ),
                ),
              ],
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
    double h = HSVColor.fromColor(link.suit.baseColor).hue;
    double v = HSVColor.fromColor(link.suit.baseColor).value;
    await showModalBottomSheet<void>(
      context: context,
      backgroundColor: const Color(0xFF1A0B2E),
      builder: (ctx) {
        return StatefulBuilder(
          builder: (ctx, setS) {
            final c = HSVColor.fromAHSV(1, h, 0.85, v).toColor();
            return Padding(
              padding: const EdgeInsets.fromLTRB(16, 16, 16, 28),
              child: Column(
                mainAxisSize: MainAxisSize.min,
                children: [
                  Container(
                    height: 48,
                    decoration: BoxDecoration(
                      color: c,
                      borderRadius: BorderRadius.circular(10),
                    ),
                  ),
                  Slider(
                    value: h,
                    max: 359,
                    onChanged: (x) => setS(() => h = x),
                    onChangeEnd: (_) => link.applyCustomColor(
                      HSVColor.fromAHSV(1, h, 0.85, v).toColor(),
                    ),
                  ),
                  Slider(
                    value: v,
                    onChanged: (x) => setS(() => v = x),
                    onChangeEnd: (_) => link.applyCustomColor(
                      HSVColor.fromAHSV(1, h, 0.85, v).toColor(),
                    ),
                  ),
                ],
              ),
            );
          },
        );
      },
    );
  }
}
