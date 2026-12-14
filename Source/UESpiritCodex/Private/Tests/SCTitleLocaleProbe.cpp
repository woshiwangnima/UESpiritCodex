#if WITH_DEV_AUTOMATION_TESTS
#include "Containers/Ticker.h"
#include "Framework/Application/SlateApplication.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "UI/Gameplay/SCTitleScreen.h"
#include "UObject/UObjectIterator.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"

// Run only in a standalone -game process with an explicitly isolated user directory.
static FAutoConsoleCommand GVerifyTitleLocale(
	TEXT("sc.VerifyTitleLocale"),
		TEXT("Verify arranged title toggle; requires -SCLocaleBefore=zh or en and -UserDir."),
			FConsoleCommandDelegate::CreateLambda([] {
				FString Before, UserDir;
				if (!FParse::Value(
						FCommandLine::Get(),
						TEXT("SCLocaleBefore="), Before) ||
						(Before != TEXT("zh") && Before != TEXT("en")) ||
						 !FParse::Value(
							 FCommandLine::Get(),
							 TEXT("UserDir="), UserDir) ||
							 !FParse::Param(FCommandLine::Get(), TEXT("game")))
				{
					return;
				}
				FTSTicker::GetCoreTicker().AddTicker(
					FTickerDelegate::CreateLambda([Before,
												   Stage = 0,
												   Attempts = 0,
												   Tree = TWeakObjectPtr<UWidgetTree>(),
												   Label = TWeakObjectPtr<UTextBlock>()](float) mutable {
						auto Fail = [](const TCHAR* Reason) {
							UE_LOG(LogTemp, Error, TEXT("LocaleProbe FAIL: %s"), Reason);
							FPlatformMisc::RequestExitWithStatus(false, 1);
							return false;
						};
						if (++Attempts > 30)
						{
							return Fail(TEXT("timeout waiting for title"));
						}
						if (Stage == 3)
						{
							FPlatformMisc::RequestExit(false);
							return false;
						}
						for (TObjectIterator<USCTitleScreen> It; It; ++It)
						{
							if (!It->IsActivated() || !It->WidgetTree || !GEngine->GameViewport ||
								It->GetWorld() != GEngine->GameViewport->GetWorld())
							{
								continue;
							}
							auto* Current = Cast<UTextBlock>(It->WidgetTree->FindWidget(TEXT("NewLabel")));
							auto* New = Cast<UButton>(It->WidgetTree->FindWidget(TEXT("NewButton")));
							if (!New || !Current)
							{
								return Fail(TEXT("missing bound widgets"));
							}
							auto* Button = Cast<UButton>(New->GetParent()->GetChildAt(3));
							if (!Button || !Button->GetCachedWidget())
							{
								return Fail(TEXT("missing arranged language button"));
							}
							if (Stage == 0)
							{
								Tree = It->WidgetTree;
								Label = Current;
							}
							if (Tree.Get() != It->WidgetTree || Label.Get() != Current)
							{
								return Fail(TEXT("widget replaced"));
							}
							const bool Chinese = (Before == TEXT("zh")) != (Stage == 2);
							UE_LOG(
								LogTemp,
								Display,
								TEXT("LocaleProbe stage=%d tree=%p label=%p text='%s'"),
									Stage,
									Tree.Get(),
									Current,
									*Current->GetText().ToString());
							if (Current->GetText().ToString() != (Chinese ? TEXT("新的旅程") : TEXT("New game")))
							{
								return Fail(TEXT("unexpected label"));
							}
							if (Stage == 1)
							{
								auto& App = FSlateApplication::Get();
								const auto& Geometry = Button->GetCachedGeometry();
								const FVector2D Point = Geometry.GetAbsolutePositionAtCoordinates(FVector2D(.5, .5));
								auto Path = App.LocateWindowUnderMouse(Point, App.GetInteractiveTopLevelWindows());
								UE_LOG(
									LogTemp,
									Display,
									TEXT("LocaleProbe desktop=%s size=%s path=%s"),
										*Point.ToString(),
										*FVector2D(Geometry.GetLocalSize()).ToString(),
										*Path.ToString());
								if (!Path.ContainsWidget(Button->GetCachedWidget().Get()))
								{
									return Fail(TEXT("center blocked"));
								}
								TSet<FKey> Keys;
								App.RoutePointerMoveEvent(
									Path,
									FPointerEvent(0, Point, Point, Keys, EKeys::Invalid, 0, FModifierKeysState()),
									false);
								Keys.Add(EKeys::LeftMouseButton);
								App.RoutePointerDownEvent(
									Path,
									FPointerEvent(
										0, Point, Point, Keys, EKeys::LeftMouseButton, 0, FModifierKeysState()));
								Keys.Empty();
								App.RoutePointerUpEvent(
									Path,
									FPointerEvent(
										0, Point, Point, Keys, EKeys::LeftMouseButton, 0, FModifierKeysState()));
								if (Current->GetText().ToString() != (Chinese ? TEXT("New game") : TEXT("新的旅程")))
								{
									return Fail(TEXT("release did not toggle label"));
								}
							}
							else
							{
								FScreenshotRequest::RequestScreenshot(
									FPaths::ScreenShotDir() / FString::Printf(
																  TEXT("%s-%s.png"),
																	  *Before,
																	  Stage == 0
																	  ? TEXT("before"): TEXT("after")),
																	  true,
																	  false);
							}
							++Stage;
							break;
						}
						return true;
					}),
					2.f);
			}));
#endif
