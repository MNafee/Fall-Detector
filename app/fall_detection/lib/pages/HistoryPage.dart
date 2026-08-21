import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:http/http.dart' as http;

class HistoryPage extends StatefulWidget {
  const HistoryPage({super.key});

  @override
  State<HistoryPage> createState() => _HistoryPageState();
}

class _HistoryPageState extends State<HistoryPage> {
  final String backendUrl = "https://fall-detector-backend.onrender.com";
  late Future<List<String>> _historyFuture;

  @override
  void initState() {
    super.initState();
    _historyFuture = getHistory();
  }

  Future<List<String>> getHistory() async {
    final response = await http.get(Uri.parse('$backendUrl/history'));

    if (response.statusCode != 200) {
      throw Exception('Failed to load history');
    }

    final decoded = jsonDecode(response.body) as Map<String, dynamic>;
    final history = (decoded['history'] as List<dynamic>? ?? [])
        .map((entry) => entry['timestamp']?.toString() ?? '')
        .where((timestamp) => timestamp.isNotEmpty)
        .toList();

    return history.reversed.toList();
  }

  String formatTimestamp(String timestamp) {
    final parsedTime = DateTime.tryParse(timestamp);
    if (parsedTime == null) {
      return timestamp;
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
      appBar: AppBar(
        title: const Text('Fall History'),
        backgroundColor: Colors.teal,
      ),
      body: FutureBuilder<List<String>>(
        future: _historyFuture,
        builder: (context, snapshot) {
          if (snapshot.connectionState == ConnectionState.waiting) {
            return const Center(child: CircularProgressIndicator());
          }

          if (snapshot.hasError) {
            return Center(
              child: Text(
                'Failed to load history',
                style: Theme.of(context).textTheme.titleMedium,
              ),
            );
          }

          final history = snapshot.data ?? [];

          if (history.isEmpty) {
            return const Center(child: Text('No history available'));
          }

          return ListView.separated(
            padding: const EdgeInsets.all(16),
            itemCount: history.length,
            separatorBuilder: (context, index) => const SizedBox(height: 12),
            itemBuilder: (context, index) {
              final timestamp = history[index];

              return Container(
                padding: const EdgeInsets.all(16),
                decoration: BoxDecoration(
                  color: Colors.teal.shade50,
                  borderRadius: BorderRadius.circular(12),
                  border: Border.all(color: Colors.teal.shade100),
                ),
                child: Text(
                  formatTimestamp(timestamp),
                  style: const TextStyle(fontSize: 16),
                ),
              );
            },
          );
        },
      ),
    );
  }
}
