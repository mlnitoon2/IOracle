package com.bigbluebubble.ioracle;

import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.sqlite.SQLiteDatabase;
import android.database.sqlite.SQLiteOpenHelper;
import java.util.ArrayList;

final class OracleDatabase extends SQLiteOpenHelper {
    OracleDatabase(Context context) { super(context,"iOracle.db3",null,1); }
    @Override public void onCreate(SQLiteDatabase db) {
        db.execSQL("CREATE TABLE Questions(QuestionID INT PRIMARY KEY NOT NULL UNIQUE,Question CHAR(255),ExpiryDate DATETIME,Category INT,Type INT)");
        db.execSQL("CREATE TABLE Answers(QuestionID INT NOT NULL,AnswerID INT NOT NULL,Answer TEXT(255),Weight REAL,PRIMARY KEY(QuestionID,AnswerID))");
        db.execSQL("CREATE TABLE AnswerKey(QuestionID INTEGER PRIMARY KEY,AnswerID INTEGER,ActivationDate DATETIME,Source CHAR(255))");
        db.execSQL("CREATE TABLE Predictions(QuestionID INT,Survey INT DEFAULT(0),AnswerID INT,DateAnswered DATETIME,Wager INTEGER DEFAULT(0),PRIMARY KEY(QuestionID,Survey))");
    }
    @Override public void onUpgrade(SQLiteDatabase db,int oldVersion,int newVersion) {}
    void questions(String[][] rows) {
        SQLiteDatabase db=getWritableDatabase();
        db.beginTransaction();
        try {
            for(String[] row:rows) {
                int id=Integer.parseInt(row[0]);
                ContentValues q=new ContentValues();
                q.put("QuestionID",id);q.put("Question",row[1]);q.put("ExpiryDate",Long.parseLong(row[2]));
                q.put("Category",Integer.parseInt(row[3]));q.put("Type",Integer.parseInt(row[4]));
                db.insertWithOnConflict("Questions",null,q,SQLiteDatabase.CONFLICT_IGNORE);
                for(int i=5;i+1<row.length;i+=2) {
                    ContentValues a=new ContentValues();
                    a.put("QuestionID",id);a.put("AnswerID",Integer.parseInt(row[i]));a.put("Answer",row[i+1]);
                    db.insertWithOnConflict("Answers",null,a,SQLiteDatabase.CONFLICT_IGNORE);
                }
            }
            db.setTransactionSuccessful();
        }finally{db.endTransaction();}
    }
    void predict(int question,int answer,int survey,int wager) {
        if(wager<1 || wager>5)throw new IllegalArgumentException("Invalid wager");
        ContentValues p=new ContentValues();
        p.put("QuestionID",question);p.put("AnswerID",answer);p.put("Survey",survey);
        p.put("DateAnswered",System.currentTimeMillis()/1000L);p.put("Wager",wager);
        getWritableDatabase().insertWithOnConflict("Predictions",null,p,SQLiteDatabase.CONFLICT_IGNORE);
    }
    Integer prediction(int question) {
        try(Cursor c=getReadableDatabase().rawQuery("SELECT AnswerID FROM Predictions WHERE QuestionID=? AND Survey=0",new String[]{String.valueOf(question)})){
            return c.moveToFirst()?c.getInt(0):null;
        }
    }
    int[] unanswered() {
        ArrayList<Integer> ids=new ArrayList<>();
        try(Cursor c=getReadableDatabase().rawQuery("SELECT DISTINCT QuestionID FROM Predictions WHERE Survey=0 AND NOT EXISTS (SELECT 1 FROM AnswerKey WHERE AnswerKey.QuestionID=Predictions.QuestionID)",null)){
            while(c.moveToNext())ids.add(c.getInt(0));
        }
        int[] result=new int[ids.size()];for(int i=0;i<ids.size();i++)result[i]=ids.get(i);
        return result;
    }
    void answers(String[][] rows) {
        SQLiteDatabase db=getWritableDatabase();db.beginTransaction();
        try {
            for(String[] row:rows) {
                ContentValues a=new ContentValues();
                a.put("QuestionID",Integer.parseInt(row[0]));a.put("AnswerID",Integer.parseInt(row[1]));
                a.put("ActivationDate",Long.parseLong(row[2]));a.put("Source",row[3]);
                db.insertWithOnConflict("AnswerKey",null,a,SQLiteDatabase.CONFLICT_IGNORE);
            }
            db.setTransactionSuccessful();
        }finally{db.endTransaction();}
    }
    int[] populationRows() {
        ArrayList<Integer> rows=new ArrayList<>();
        String sql="SELECT P.QuestionID,Q.Category,P.Wager,CASE WHEN K.QuestionID IS NULL THEN 0 WHEN P.AnswerID=K.AnswerID THEN 1 ELSE -1 END FROM Predictions P JOIN Questions Q ON Q.QuestionID=P.QuestionID LEFT JOIN AnswerKey K ON K.QuestionID=P.QuestionID WHERE P.Survey=0 AND P.Wager BETWEEN 1 AND 5 ORDER BY K.QuestionID IS NULL,K.ActivationDate,P.DateAnswered,P.QuestionID";
        try(Cursor c=getReadableDatabase().rawQuery(sql,null)){
            while(c.moveToNext())for(int i=0;i<4;i++)rows.add(c.getInt(i));
        }
        int[] result=new int[rows.size()];
        for(int i=0;i<result.length;i++)result[i]=rows.get(i);
        return result;
    }
    String[] results() {
        ArrayList<String> rows=new ArrayList<>();
        String sql="SELECT Q.Question,P.AnswerID,K.AnswerID,A.Answer,B.Answer,P.Wager FROM Predictions P JOIN Questions Q ON Q.QuestionID=P.QuestionID LEFT JOIN AnswerKey K ON K.QuestionID=P.QuestionID LEFT JOIN Answers A ON A.QuestionID=P.QuestionID AND A.AnswerID=P.AnswerID LEFT JOIN Answers B ON B.QuestionID=P.QuestionID AND B.AnswerID=K.AnswerID WHERE P.Survey=0 ORDER BY P.DateAnswered DESC";
        try(Cursor c=getReadableDatabase().rawQuery(sql,null)){
            while(c.moveToNext())rows.add(c.getString(0)+"\nYou chose: "+c.getString(3)+" — "+(c.isNull(2)?"Pending":(c.getInt(1)==c.getInt(2)?"Correct":"Incorrect")+" · Answer: "+c.getString(4))+"\nWager: "+c.getInt(5)+" followers");
        }
        return rows.toArray(new String[0]);
    }
}
