from fastapi import FastAPI
import firebase_admin
from firebase_admin import credentials, messaging
import asyncio

cred = credentials.Certificate("serviceAccountKey.json")

firebase_admin.initialize_app(cred)

app = FastAPI()
hasFallen = False



@app.get("/")
def home():
    return {"message": "Fall detection backend is running!"}


@app.post("/fall")
async def detect_fall():
        global hasFallen
        if hasFallen:
            return {
                "status": "ok",
                "message": "Fall detected!",
                "alert": hasFallen
            }
        
        hasFallen = True

        send_notification()
        asyncio.create_task(notification_loop())

        return {
        "status": "ok",
        "message": "Fall detected!",
        "alert": hasFallen
    }

@app.post("/cancel")
def cancel_fall():
    global hasFallen
    hasFallen = False
    return {
        "status": "ok",
        "message": "Fall detection canceled.",
        "alert": hasFallen
    }

@app.get("/status")
def get_status():
    return {
        "status": "ok",
        "alert": hasFallen
    }

def send_notification():
    message = messaging.Message(
        notification=messaging.Notification(
            title="🚨 Fall Detected",
            body="A possible fall has been detected."
        ),
        topic="fall_alerts"
    )

    response = messaging.send(message)

    print("Notification sent:", response)




async def notification_loop():
    global hasFallen

    while hasFallen:
        await asyncio.sleep(60)

        if hasFallen:
            send_notification()