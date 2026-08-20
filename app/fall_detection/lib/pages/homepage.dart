import 'dart:async';

import 'package:flutter/material.dart';
import 'package:http/http.dart' as http;

import 'dart:convert';

import 'package:firebase_messaging/firebase_messaging.dart';

class HomePage extends StatefulWidget {
  const HomePage({super.key});

  @override
  State<HomePage> createState() => _HomePageState();
}

class _HomePageState extends State<HomePage> {
  bool fallState = false;
  StreamSubscription<RemoteMessage>? _msgSub;
  final String backendUrl = "http://192.168.1.4:8000";
  Timer? statusTimer;

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: Colors.teal[100],
      appBar: AppBar(
        title: const Text('idk what to call it '),
        backgroundColor: Colors.teal,
      ),
      body: Center(
        child: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            Text(
              'Status: ${fallState ? 'Fall Detected' : 'Normal'}',
              style: const TextStyle(fontSize: 24),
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

  Future<bool> getAlertStatus() async {
    final response = await http.get(Uri.parse('$backendUrl/status'));

    if (response.statusCode == 200) {
      final data = jsonDecode(response.body);

      return data['alert'];
    }

    throw Exception('Failed to get status');
  }

  Future<void> updateStatus() async {
    try {
      final status = await getAlertStatus();

      setState(() {
        fallState = status;
        print('Status updated: $fallState');
      });
    } catch (e) {
      print(e);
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
