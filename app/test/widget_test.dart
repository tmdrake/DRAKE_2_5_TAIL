import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'package:drake_2_5_app/main.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  testWidgets('Drake 2.5 home loads', (tester) async {
    SharedPreferences.setMockInitialValues({});
    await tester.pumpWidget(const Drake25App());
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 50));
    expect(find.text('Drake 2.5'), findsOneWidget);
    expect(find.text('Scan for tails'), findsOneWidget);
  });
}
