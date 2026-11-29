package com.bigbluebubble.ioracle;

import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.sqlite.SQLiteDatabase;
import android.database.sqlite.SQLiteOpenHelper;
import java.util.ArrayList;

final class OracleDatabase extends SQLiteOpenHelper {
    OracleDatabase(Context context) { super(context,"iOracle.db3",null,3); }
    @Override public void onCreate(SQLiteDatabase db) {
        db.execSQL("CREATE TABLE Questions(QuestionID INT PRIMARY KEY NOT NULL UNIQUE,Question CHAR(255),ExpiryDate DATETIME,Category INT,Type INT)");
        db.execSQL("CREATE TABLE Answers(QuestionID INT NOT NULL,AnswerID INT NOT NULL,Answer TEXT(255),Weight REAL,PRIMARY KEY(QuestionID,AnswerID))");
        db.execSQL("CREATE TABLE AnswerKey(QuestionID INTEGER PRIMARY KEY,AnswerID INTEGER,ActivationDate DATETIME,Source CHAR(255))");
        db.execSQL("CREATE TABLE Predictions(QuestionID INT,Survey INT DEFAULT(0),AnswerID INT,DateAnswered DATETIME,Wager INTEGER DEFAULT(0),PRIMARY KEY(QuestionID,Survey))");
        db.execSQL("CREATE TABLE ResolutionClaims(QuestionID INTEGER PRIMARY KEY,ClaimOrder INTEGER NOT NULL UNIQUE,AwardRuby INTEGER NOT NULL)");
        createPending(db);
    }
    private static void createPending(SQLiteDatabase db) {
        db.execSQL("CREATE TABLE IF NOT EXISTS PendingPredictions(QuestionID INTEGER NOT NULL,Survey INTEGER NOT NULL,AnswerID INTEGER NOT NULL,Wager INTEGER NOT NULL,Created INTEGER NOT NULL,PRIMARY KEY(QuestionID,Survey))");
    }
    // Portable claim ledger; existing four original tables are unchanged.
    @Override public void onUpgrade(SQLiteDatabase db,int oldVersion,int newVersion) {
        if(oldVersion<2){
            db.execSQL("CREATE TABLE ResolutionClaims(QuestionID INTEGER PRIMARY KEY,ClaimOrder INTEGER NOT NULL UNIQUE,AwardRuby INTEGER NOT NULL)");
            // Before v2 all known answers were automatically settled.
            try(Cursor c=db.rawQuery("SELECT P.QuestionID FROM Predictions P JOIN AnswerKey K ON K.QuestionID=P.QuestionID WHERE P.Survey=0 AND P.Wager BETWEEN 1 AND 5 ORDER BY K.ActivationDate,P.DateAnswered,P.QuestionID",null)){
                int order=0;
                while(c.moveToNext())db.execSQL("INSERT INTO ResolutionClaims VALUES(?,?,0)",new Object[]{c.getInt(0),++order});
            }
        }
        if(oldVersion<3)createPending(db);
    }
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
        if((survey==0 && (wager<1 || wager>5)) || (survey==1 && wager!=0) || (survey!=0 && survey!=1))throw new IllegalArgumentException("Invalid wager or survey flag");
        ContentValues p=new ContentValues();
        p.put("QuestionID",question);p.put("AnswerID",answer);p.put("Survey",survey);
        p.put("DateAnswered",System.currentTimeMillis()/1000L);p.put("Wager",wager);
        getWritableDatabase().insertWithOnConflict("Predictions",null,p,SQLiteDatabase.CONFLICT_IGNORE);
    }
    // A request is journaled before transport; the original four tables
    // remain unchanged. Finalizing a confirmed vote and clearing its outbox
    // entry share one SQLite transaction.
    void stagePrediction(int question,int answer,int survey,int wager) {
        if(question<0||answer<0||(survey==0&&(wager<1||wager>5))||
           (survey==1&&wager!=0)||(survey!=0&&survey!=1))
            throw new IllegalArgumentException("Invalid pending prediction");
        SQLiteDatabase db=getWritableDatabase();db.beginTransaction();
        try {
            Integer accepted=prediction(question,survey);
            if(accepted!=null)throw new IllegalStateException("Prediction already recorded");
            try(Cursor cur=db.rawQuery("SELECT AnswerID,Wager FROM PendingPredictions WHERE QuestionID=? AND Survey=?",
                    new String[]{String.valueOf(question),String.valueOf(survey)})){
                if(cur.moveToFirst()) {
                    if(cur.getInt(0)!=answer||cur.getInt(1)!=wager)
                        throw new IllegalStateException("A different prediction is awaiting confirmation");
                }else db.execSQL("INSERT INTO PendingPredictions VALUES(?,?,?,?,?)",
                        new Object[]{question,survey,answer,wager,System.currentTimeMillis()/1000L});
            }
            db.setTransactionSuccessful();
        }finally{db.endTransaction();}
    }
    int[][] pendingPredictions(){
        ArrayList<int[]> rows=new ArrayList<>();
        try(Cursor cur=getReadableDatabase().rawQuery("SELECT QuestionID,AnswerID,Survey,Wager FROM PendingPredictions ORDER BY Created,QuestionID,Survey",null)){
            while(cur.moveToNext())rows.add(new int[]{cur.getInt(0),cur.getInt(1),cur.getInt(2),cur.getInt(3)});
        }
        return rows.toArray(new int[0][]);
    }
    void confirmPrediction(int question,int survey){
        SQLiteDatabase db=getWritableDatabase();db.beginTransaction();
        try{
            db.execSQL("INSERT OR IGNORE INTO Predictions(QuestionID,Survey,AnswerID,DateAnswered,Wager) SELECT QuestionID,Survey,AnswerID,Created,Wager FROM PendingPredictions WHERE QuestionID=? AND Survey=?",new Object[]{question,survey});
            db.execSQL("DELETE FROM PendingPredictions WHERE QuestionID=? AND Survey=?",new Object[]{question,survey});
            db.setTransactionSuccessful();
        }finally{db.endTransaction();}
    }
    void rejectPrediction(int question,int survey){
        getWritableDatabase().delete("PendingPredictions","QuestionID=? AND Survey=?",new String[]{String.valueOf(question),String.valueOf(survey)});
    }
    Integer prediction(int question) { return prediction(question,0); }
    Integer prediction(int question,int survey) {
        try(Cursor c=getReadableDatabase().rawQuery("SELECT AnswerID FROM Predictions WHERE QuestionID=? AND Survey=?",new String[]{String.valueOf(question),String.valueOf(survey)})){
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
        String sql="SELECT P.QuestionID,Q.Category,P.Wager,CASE WHEN K.QuestionID IS NULL THEN 0 WHEN C.QuestionID IS NULL THEN 2 WHEN P.AnswerID=K.AnswerID THEN 1 ELSE -1 END FROM Predictions P JOIN Questions Q ON Q.QuestionID=P.QuestionID LEFT JOIN AnswerKey K ON K.QuestionID=P.QuestionID LEFT JOIN ResolutionClaims C ON C.QuestionID=P.QuestionID WHERE P.Survey=0 AND P.Wager BETWEEN 1 AND 5 ORDER BY C.QuestionID IS NULL,C.ClaimOrder,P.DateAnswered,P.QuestionID";
        try(Cursor c=getReadableDatabase().rawQuery(sql,null)){
            while(c.moveToNext())for(int i=0;i<4;i++)rows.add(c.getInt(i));
        }
        int[] result=new int[rows.size()];
        for(int i=0;i<result.length;i++)result[i]=rows.get(i);
        return result;
    }
    String[] question(int qid) {
        ArrayList<String> result=new ArrayList<>();
        String[] args={String.valueOf(qid)};
        try(Cursor c=getReadableDatabase().rawQuery("SELECT QuestionID,Question,ExpiryDate,Category,Type FROM Questions WHERE QuestionID=?",args)){
            if(!c.moveToFirst())return null;
            for(int i=0;i<5;i++)result.add(c.getString(i));
        }
        try(Cursor c=getReadableDatabase().rawQuery("SELECT AnswerID,Answer FROM Answers WHERE QuestionID=? ORDER BY AnswerID",args)){
            while(c.moveToNext()){result.add(c.getString(0));result.add(c.getString(1));}
        }
        return result.toArray(new String[0]);
    }
    String[] resolution(int qid) {
        String sql="SELECT Q.Question,A.Answer,B.Answer,K.Source,P.Wager,P.AnswerID=K.AnswerID FROM Predictions P JOIN Questions Q ON Q.QuestionID=P.QuestionID JOIN AnswerKey K ON K.QuestionID=P.QuestionID JOIN Answers A ON A.QuestionID=P.QuestionID AND A.AnswerID=P.AnswerID JOIN Answers B ON B.QuestionID=P.QuestionID AND B.AnswerID=K.AnswerID LEFT JOIN ResolutionClaims C ON C.QuestionID=P.QuestionID WHERE P.Survey=0 AND P.QuestionID=? AND C.QuestionID IS NULL AND P.Wager BETWEEN 1 AND 5";
        try(Cursor c=getReadableDatabase().rawQuery(sql,new String[]{String.valueOf(qid)})){
            if(!c.moveToFirst())return null;
            String[] result=new String[6];
            for(int i=0;i<6;i++)result[i]=c.getString(i);
            return result;
        }
    }
    boolean claim(int qid) {
        SQLiteDatabase db=getWritableDatabase();db.beginTransaction();
        try{
            String[] row=resolution(qid);
            if(row==null)return false;
            db.execSQL("INSERT INTO ResolutionClaims SELECT ?,COALESCE(MAX(ClaimOrder),0)+1,? FROM ResolutionClaims",new Object[]{qid,"1".equals(row[5])?1:0});
            db.setTransactionSuccessful();return true;
        }finally{db.endTransaction();}
    }
    int[] rubyClaims() {
        ArrayList<Integer> rows=new ArrayList<>();
        try(Cursor c=getReadableDatabase().rawQuery("SELECT QuestionID FROM ResolutionClaims WHERE AwardRuby=1 ORDER BY ClaimOrder",null)){
            while(c.moveToNext())rows.add(c.getInt(0));
        }
        int[] result=new int[rows.size()];for(int i=0;i<result.length;i++)result[i]=rows.get(i);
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
