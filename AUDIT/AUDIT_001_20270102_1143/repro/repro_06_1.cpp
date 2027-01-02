#include <gtest/gtest.h>
#include <string>
#include "kds/server/expeditor.hpp"
#include "kds/server/volume_census.hpp"
#include "sim/instance.hpp"
using namespace kds;
struct R : ::testing::Test {
    std::unique_ptr<sim::SimInstance> db_;
    std::string Run(const std::string& s){ return db_->Execute(s); }
    void Go(bool del) {
        sim::SimInstance::Options o; o.lock_table=true; o.unlink_emptied_leaves=true;
        auto c=sim::SimInstance::Create(o); ASSERT_TRUE(c.ok())<<c.status().message(); db_=std::move(c.value());
        Run("BEGIN"); Run("CREATE TABLE loser (id int64, v int64, s varchar)");
        for(int k=1;k<=300;++k) Run("INSERT INTO loser VALUES ("+std::to_string(k)+", 1, '"+std::string(400,'z')+"')");
        ASSERT_EQ(Run("SYNC"),"OK synced"); db_->Crash(); Status s=db_->Reboot(); ASSERT_TRUE(s.ok())<<s.message();
        ASSERT_EQ(db_->recovery().undone_creates.size(),1u); auto burned=db_->recovery().undone_creates.front().oid;
        Run("CREATE TABLE taker (id int64, v int64, s varchar(400))");
        auto t=db_->catalog().FindTableOidByName(catalog::kNamespacePublic,"taker"); ASSERT_TRUE(t.ok()); ASSERT_EQ(t.value(),burned);
        for(int k=1;k<=300;++k) Run("INSERT INTO taker VALUES ("+std::to_string(k)+", "+std::to_string(k)+", '"+std::string(390,'y')+"')");
        int want=300;
        if(del){ printf("%s\n",Run("DELETE FROM taker WHERE id >= 60 AND id <= 120").c_str()); want=300-61; }
        printf("unlinked before reclaim: %llu, count before: %s\n",(unsigned long long)db_->leaves_unlinked(),Run("SELECT COUNT(*) FROM taker").c_str());
        for(int i=0;i<40;++i){ auto w=db_->dispatcher().StepTombstoneRetire(16); ASSERT_TRUE(w.ok()); } { auto q=db_->dispatcher().retire_queue().counters(); printf("leaves_unlinked=%llu\n",(unsigned long long)q.leaves_unlinked); }
        printf("unlinked at reclaim: %llu\n",(unsigned long long)db_->leaves_unlinked());
        Status r=db_->SettleReclaim(); printf("settle: %s refused=%llu freed=%llu\n",r.ok()?"ok":std::string(r.message()).c_str(),(unsigned long long)db_->reclaim_counters().refused.load(),(unsigned long long)db_->store().pages_freed());
        std::string n=Run("SELECT COUNT(*) FROM taker"); printf("count after: %s (want %d)\n",n.c_str(),want);
        std::string one=Run("SELECT v FROM taker WHERE id = 290"); printf("id 290: %s\n",one.substr(0,200).c_str());
        EXPECT_NE(n.find(std::to_string(want)),std::string::npos); EXPECT_NE(one.find("290"),std::string::npos);
    }
};
TEST_F(R,Control){Go(false);} TEST_F(R,Deleted){Go(true);}
