from firebase_functions import db_fn
from firebase_admin import initialize_app, messaging

# Initialize the Admin SDK
initialize_app()

@db_fn.on_value_written(
    reference="/is_falling",
    region="europe-west1" # Matches your default database location!
)
def send_fall_alert(event: db_fn.Event[db_fn.Change]) -> None:
    # If the database node was deleted, exit
    if event.data.after is None:
        return

    is_falling = event.data.after

    # Send notification if a fall is detected
    if is_falling is True:
        message = messaging.Message(
            notification=messaging.Notification(
                title="⚠️ ALERT: Fall Detected!",
                body="Grandpa has fallen. Please check on him immediately!"
            ),
            topic="fall_alerts" # Family members will subscribe to this
        )
        try:
            response = messaging.send(message)
            print("Successfully sent message:", response)
        except Exception as e:
            print("Error sending message:", e)
