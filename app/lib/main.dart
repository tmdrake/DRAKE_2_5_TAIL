import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'ble/tail_link.dart';
import 'ui/home_page.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setPreferredOrientations([DeviceOrientation.portraitUp]);
  SystemChrome.setEnabledSystemUIMode(SystemUiMode.edgeToEdge);
  SystemChrome.setSystemUIOverlayStyle(
    const SystemUiOverlayStyle(
      statusBarColor: Colors.transparent,
      systemNavigationBarColor: Colors.transparent,
      statusBarIconBrightness: Brightness.light,
      systemNavigationBarIconBrightness: Brightness.light,
    ),
  );
  runApp(const Drake25App());
}

class Drake25App extends StatefulWidget {
  const Drake25App({super.key});

  @override
  State<Drake25App> createState() => _Drake25AppState();
}

class _Drake25AppState extends State<Drake25App> {
  final TailLink _link = TailLink();
  bool _ready = false;

  @override
  void initState() {
    super.initState();
    _bootstrap();
  }

  Future<void> _bootstrap() async {
    try {
      await _link.init();
    } catch (_) {}
    if (mounted) setState(() => _ready = true);
    WidgetsBinding.instance.addPostFrameCallback((_) async {
      if (!mounted) return;
      if (_link.keepLinked &&
          _link.savedRemoteId != null &&
          _link.savedRemoteId!.isNotEmpty) {
        try {
          await _link.startLink(preferSaved: true);
        } catch (_) {}
      }
    });
  }

  @override
  void dispose() {
    _link.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Drake 2.5',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        useMaterial3: true,
        brightness: Brightness.dark,
        colorScheme: ColorScheme.fromSeed(
          seedColor: const Color(0xFF7B2CBF),
          brightness: Brightness.dark,
          primary: const Color(0xFF9D4EDD),
          secondary: const Color(0xFF00D4FF),
          surface: const Color(0xFF1A0B2E),
        ),
        scaffoldBackgroundColor: const Color(0xFF0D0618),
      ),
      home: _ready
          ? HomePage(link: _link)
          : const Scaffold(
              backgroundColor: Color(0xFF0D0618),
              body: Center(child: CircularProgressIndicator()),
            ),
    );
  }
}
