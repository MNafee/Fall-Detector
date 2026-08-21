import 'dart:async';

import 'package:flutter/material.dart';
import 'package:http/http.dart' as http;

import 'dart:convert';

import 'package:firebase_messaging/firebase_messaging.dart';
import 'package:fall_detection/pages/HistoryPage.dart';

class HomePage extends StatefulWidget {
  const HomePage({super.key});

  @override
  State<HomePage> createState() => _HomePageState();
}

class _HomePageState extends State<HomePage> {
  bool fallState = false;
  String fallTime = '';
  StreamSubscription<RemoteMessage>? _msgSub;
  final String backendUrl = "https://fall-detector-backend.onrender.com";
  Timer? statusTimer;

  String get formattedFallTime {
    if (fallTime.isEmpty) {
      return '';
    }

    final parsedTime = DateTime.tryParse(fallTime);
    if (parsedTime == null) {
      return fallTime;
    }

    final localTime = parsedTime.toLocal();
    final hour = localTime.hour % 12 == 0 ? 12 : localTime.hour % 12;
    final minute = localTime.minute.toString().padLeft(2, '0');
    final period = localTime.hour >= 12 ? 'PM' : 'AM';

    return '${_monthName(localTime.month)} ${localTime.day}, ${localTime.year} at $hour:$minute $period';
  }

  String _monthName(int month) {
    const months = [
      'Jan',
      'Feb',
      'Mar',
      'Apr',
      'May',
      'Jun',
      'Jul',
      'Aug',
      'Sep',
      'Oct',
      'Nov',
      'Dec',
    ];

    if (month < 1 || month > months.length) {
      return '';
    }

    return months[month - 1];
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: Colors.teal[100],
      appBar: AppBar(
        title: const Text('idk what to call it '),
        backgroundColor: Colors.teal,
        actions: [
          IconButton(
            icon: const Icon(Icons.history),
            onPressed: () {
              Navigator.push(
                context,
                MaterialPageRoute(builder: (context) => const HistoryPage()),
              );
            },
          ),
        ],
      ),
      body: Center(
        child: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            Text(
              'Status: ${fallState ? 'Fall Detected' : 'Normal'}',
              style: const TextStyle(fontSize: 24),
            ),
            if (fallState && formattedFallTime.isNotEmpty)
              Padding(
                padding: const EdgeInsets.only(top: 6.0, bottom: 20.0),
                child: Text(
                  formattedFallTime,
                  style: const TextStyle(fontSize: 16),
                ),
              ),
            GestureDetector(
              onTap: cancelAlert,
              child: Container(
                padding: const EdgeInsets.all(16.0),
                decoration: BoxDecoration(
                  color: Colors.red,
                  borderRadius: BorderRadius.circular(8.0),
                ),
                child: const Text(
                  'Stop',
                  style: TextStyle(color: Colors.white),
                ),
              ),
            ),
          ],
        ),
      ),
    );
  }

  @override
  void initState() {
    super.initState();
    _setupMessaging();
    updateStatus();

    statusTimer = Timer.periodic(
      const Duration(seconds: 5),
      (_) => updateStatus(),
    );
  }

  void _setupMessaging() async {
    final messaging = FirebaseMessaging.instance;
    try {
      await messaging.requestPermission(
        alert: true,
        announcement: false,
        badge: true,
        carPlay: false,
        criticalAlert: false,
        provisional: false,
        sound: true,
      );
    } catch (_) {}

    try {
      await messaging.subscribeToTopic('fall_alerts');
    } catch (_) {}

    _msgSub = FirebaseMessaging.onMessage.listen((RemoteMessage message) {
      // If a notification arrives on the topic, set fallState = true.
      setState(() => fallState = true);
    });
  }

  Future<Map> getAlertStatus() async {
    final response = await http.get(Uri.parse('$backendUrl/status'));

    if (response.statusCode == 200) {
      final data = jsonDecode(response.body);

      return data;
    }

    throw Exception('Failed to get status');
  }

  Future<void> updateStatus() async {
    try {
      final status = await getAlertStatus();

      setState(() {
        fallState = status['alert'];
        fallTime = status['time'];
        debugPrint('Status updated: $fallState at $fallTime');
      });
    } catch (e) {
      debugPrint('$e');
    }
  }

  Future<void> cancelAlert() async {
    final response = await http.post(Uri.parse('$backendUrl/cancel'));

    if (response.statusCode == 200) {
      setState(() {
        fallState = false;
      });
    } else {
      throw Exception('Failed to cancel alert');
    }
  }

  @override
  void dispose() {
    statusTimer?.cancel();
    _msgSub?.cancel();
    super.dispose();
  }
}
